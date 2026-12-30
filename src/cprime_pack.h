// cprime - the payload: a self-describing image that unpacks its own headers.
//
// The compiler ships a small named header set (compatibility.md).  In the tree
// those headers sit beside the image and the driver finds them; a cprime copied
// anywhere else would need every include handed to it with -I.  CPrime closes
// that gap by carrying its headers as a payload appended to cpc.exe and
// unpacking them to %LOCALAPPDATA%\cpc\<version> on first use, and this is the
// same mechanism for cprime:
//
//   `cprime -pack <dir> -o <out.exe>` appends every file under <dir> - as a
//   self-describing directory plus a fixed footer - to a copy of the running
//   image.  The packed image needs nothing beside it.
//
//   A packed cprime unpacks its payload to %LOCALAPPDATA%\cprime\<version>\ on
//   first use and searches that directory for includes, so a program that
//   includes any shipped header compiles with no -I at all.
//   `-print-search-dirs` prints the layout, which is what it is for: the
//   install is not hidden.
//
// The format.  The archive is `[image][file bytes...][directory][footer]`, and
// the footer is the *last 48 bytes* of the file, so a reader finds it by seeking
// to the end and never has to parse the image:
//
//   +0  magic[8]  "CPRIME01"
//   +8  u32       format revision
//   +12 u32       file count
//   +16 u32       directory bytes
//   +20 u32       reserved
//   +24 u64       directory offset (absolute, from the start of the file)
//   +32 u64       payload bytes (the file bytes and the directory together)
//   +40 u64       FNV-1a 64 over those payload bytes
//
// The directory is one record per file, in the order the tree was walked:
// `u32 name_len, u32 data_len, u64 data_off`, then `name_len` bytes of path
// (relative to the packed directory's parent, with '/' separators).  The names
// carry the layout, so the install directory is the archive:
// `-pack include` unpacks to `<install>/include/...`, exactly where cpc puts
// its own headers.
//
// There is no library payload because cprime needs none.  An import library is a
// table of a DLL's exports, and cprime reads those from the DLL itself when it
// links `-l<name>` (cprime_obj.h), so `-pack` has nothing of that kind to carry.

static const char CPRIME_VERSION_STR[] = "0.1";
static const char CPRIME_PACK_MAGIC[8] = { 'C', 'P', 'R', 'I', 'M', 'E', '0', '1' };
static const u32  CPRIME_PACK_REV = 1;
enum { CPRIME_PACK_FOOTER = 48, CPRIME_PACK_MAX_FILES = 256 };

static u32 cprime_le32(const u8* p) {
  return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

// The running image's path.  Every reader here wants it - the packer copies the
// image it is running as, the installer reads the footer out of it - and the
// driver never moves the image, so one buffer serves them all.
static cstr cprime_self_path(void) {
  static char exe[1024];
  if (!exe[0]) {
    u32 n = GetModuleFileNameA(0, exe, sizeof(exe));
    if (!n || n >= sizeof(exe)) { exe[0] = '.'; exe[1] = 0; }
  }
  return exe;
}

// Defined with the installer below; the packer needs it for its output path.
static void cprime_mkdirs(cstr path, int self);

static u64 cprime_le64(const u8* p) {
  return (u64)cprime_le32(p) | ((u64)cprime_le32(p + 4) << 32);
}

static void cprime_put_le32(u8* p, u32 v) {
  p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24);
}

static void cprime_put_le64(u8* p, u64 v) {
  cprime_put_le32(p, (u32)v);
  cprime_put_le32(p + 4, (u32)(v >> 32));
}

static void cprime_put_u64_dec(char* buf, u64 cap, u64 v) {
  char dig[24];
  u32 d = 0;
  if (!v) dig[d++] = '0';
  while (v) { dig[d++] = (char)('0' + (u32)(v % 10)); v /= 10; }
  u64 k = 0;
  while (d && k + 1 < cap) buf[k++] = dig[--d];
  buf[k] = 0;
}

// --- the file list ---------------------------------------------------------

struct CprimePackFile { char name[512]; u64 size; };

struct CprimePackList {
  CprimePackFile* v;
  u32         n;
  u32         cap;
  int         overflow;
};

static void cprime_pack_add(CprimePackList* l, cstr name, u64 size) {
  if (l->n >= l->cap) { l->overflow = 1; return; }
  u64 i = 0;
  while (name[i] && i + 1 < sizeof(l->v[0].name)) { l->v[l->n].name[i] = name[i]; i++; }
  l->v[l->n].name[i] = 0;
  l->v[l->n].size = size;
  l->n++;
}

// Every file under `dir`, with `rel` (which ends in '/' or is empty) prepended
// to its name.  Directories are walked, not stored, so the archive is exactly
// the files a reader would want back.
static void cprime_pack_walk(cstr dir, cstr rel, CprimePackList* l) {
  char pattern[1024];
  cprime_path_join(dir, "*", pattern, sizeof(pattern));
  CprimeFindData fd;
  handle find = FindFirstFileA(pattern, &fd);
  if ((u64)find == CPRIME_INVALID_HANDLE) return;
  for (;;) {
    // `.` and `..` are the walk's own two lines and nothing else: a file whose
    // name really starts with a dot - the installer's own `.ready` marker, say -
    // is a file, and skipping it would silently leave it behind.
    int dot = (fd.name[0] == '.' && (fd.name[1] == 0 || (fd.name[1] == '.' && fd.name[2] == 0)));
    if (!dot) {
      char name[512];
      u64 k = 0;
      for (u64 i = 0; rel[i] && k + 1 < sizeof(name); i++) name[k++] = rel[i];
      for (u64 i = 0; fd.name[i] && k + 1 < sizeof(name); i++) name[k++] = fd.name[i];
      name[k] = 0;
      if ((fd.attrs & CPRIME_ATTR_DIRECTORY) && k + 1 < sizeof(name)) {
        name[k++] = '/';
        name[k] = 0;
        char sub[1024];
        cprime_path_join(dir, fd.name, sub, sizeof(sub));
        cprime_pack_walk(sub, name, l);
      } else if (!(fd.attrs & CPRIME_ATTR_DIRECTORY)) {
        u64 size = ((u64)fd.size_hi << 32) | (u64)fd.size_lo;
        cprime_pack_add(l, name, size);
      }
    }
    if (!FindNextFileA(find, &fd)) break;
  }
  FindClose(find);
}

// The last component of a directory path, which becomes the archive's own root
// name (`-pack include` stores `include/...`).
static void cprime_pack_base_name(cstr dir, char* out, u64 cap) {
  u64 n = cprime_len(dir);
  while (n > 0 && (dir[n - 1] == '/' || dir[n - 1] == '\\')) n--;
  u64 start = n;
  while (start > 0 && dir[start - 1] != '/' && dir[start - 1] != '\\') start--;
  u64 k = 0;
  for (u64 i = start; i < n && k + 1 < cap; i++) out[k++] = dir[i];
  out[k] = 0;
}

// --- packing ---------------------------------------------------------------

// Copy the whole file at <dir>/<name> into `dst`, which the caller has sized.
static int cprime_pack_read_into(cstr dir, cstr name, u64 size, u8* dst) {
  char path[1024];
  cprime_path_join(dir, name, path, sizeof(path));
  handle h = CreateFileA(path, CPRIME_ACCESS_READ, CPRIME_SHARE_READ, 0, CPRIME_OPEN_EXISTING,
                         CPRIME_ATTR_NORMAL, 0);
  if ((u64)h == CPRIME_INVALID_HANDLE) return 0;
  u64 done = 0;
  while (done < size) {
    u32 got = 0;
    u32 want = (u32)((size - done) > 0x40000000ull ? 0x40000000ull : (size - done));
    if (!ReadFile(h, dst + done, want, &got, 0) || !got) break;
    done += got;
  }
  CloseHandle(h);
  return done == size;
}

// `-pack <dir> -o <out>`: a copy of this image with the directory's tree
// appended.  Returns 0 and leaves a diagnostic to the caller on failure.
static int cprime_pack_self(cstr dir, cstr out) {
  CprimeBytes img;
  if (!cprime_read_file(cprime_self_path(), &img)) return 0;

  CprimePackList l;
  l.v = (CprimePackFile*)VirtualAlloc(0, (u64)CPRIME_PACK_MAX_FILES * sizeof(CprimePackFile),
                                  CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE, CPRIME_PAGE_READWRITE);
  if (!l.v) { VirtualFree(img.data, 0, CPRIME_MEM_RELEASE); return 0; }
  l.n = 0;
  l.cap = CPRIME_PACK_MAX_FILES;
  l.overflow = 0;

  char rel[512];
  cprime_pack_base_name(dir, rel, sizeof(rel) - 2);
  u64 rn = cprime_len(rel);
  if (rn + 1 < sizeof(rel)) { rel[rn++] = '/'; rel[rn] = 0; }
  cprime_pack_walk(dir, rel, &l);
  if (!l.n || l.overflow) {
    VirtualFree(l.v, 0, CPRIME_MEM_RELEASE);
    VirtualFree(img.data, 0, CPRIME_MEM_RELEASE);
    return 0;
  }

  u64 files_len = 0;
  u64 dir_len = 0;
  for (u32 i = 0; i < l.n; i++) {
    files_len += l.v[i].size;
    dir_len += 16 + cprime_len(l.v[i].name);
  }

  u64 total = img.len + files_len + dir_len + CPRIME_PACK_FOOTER;
  u8* out_buf = (u8*)VirtualAlloc(0, total, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                                  CPRIME_PAGE_READWRITE);
  if (!out_buf) {
    VirtualFree(l.v, 0, CPRIME_MEM_RELEASE);
    VirtualFree(img.data, 0, CPRIME_MEM_RELEASE);
    return 0;
  }

  for (u64 i = 0; i < img.len; i++) out_buf[i] = img.data[i];
  u64 at = img.len;
  u64 d = img.len + files_len;
  int ok = 1;
  for (u32 i = 0; i < l.n && ok; i++) {
    // The stored name carries the base (`include/cstddef`); on disk the file is
    // `<dir>/cstddef`, so the base is dropped before the read.
    if (!cprime_pack_read_into(dir, l.v[i].name + rn, l.v[i].size, out_buf + at)) { ok = 0; break; }
    u64 nl = cprime_len(l.v[i].name);
    cprime_put_le32(out_buf + d, (u32)nl);
    cprime_put_le32(out_buf + d + 4, (u32)l.v[i].size);
    cprime_put_le64(out_buf + d + 8, at);
    for (u64 k = 0; k < nl; k++) out_buf[d + 16 + k] = (u8)l.v[i].name[k];
    d += 16 + nl;
    at += l.v[i].size;
  }

  if (ok) {
    cprime_mkdirs(out, 0);
    u8* f = out_buf + img.len + files_len + dir_len;
    for (u32 i = 0; i < 8; i++) f[i] = (u8)CPRIME_PACK_MAGIC[i];
    cprime_put_le32(f + 8, CPRIME_PACK_REV);
    cprime_put_le32(f + 12, l.n);
    cprime_put_le32(f + 16, (u32)dir_len);
    cprime_put_le32(f + 20, 0);
    cprime_put_le64(f + 24, img.len + files_len);
    cprime_put_le64(f + 32, files_len + dir_len);
    cprime_put_le64(f + 40, cprime_digest(out_buf + img.len, files_len + dir_len));
    ok = cprime_write_file(out, out_buf, total);
  }

  if (ok) {
    handle o = GetStdHandle(CPRIME_STD_OUT);
    cprime_ws(o, "cprime: packed ");
    cprime_write_u64(o, l.n);
    cprime_ws(o, " files, ");
    cprime_write_u64(o, files_len);
    cprime_ws(o, " payload bytes, ");
    cprime_write_u64(o, total);
    cprime_ws(o, " image bytes -> ");
    cprime_ws(o, out);
    cprime_ws(o, "\r\n");
  }

  VirtualFree(out_buf, 0, CPRIME_MEM_RELEASE);
  VirtualFree(l.v, 0, CPRIME_MEM_RELEASE);
  VirtualFree(img.data, 0, CPRIME_MEM_RELEASE);
  return ok;
}

// --- the install -----------------------------------------------------------

static void cprime_hex64(char* out, u64 v) {
  for (u32 i = 0; i < 16; i++) out[i] = "0123456789abcdef"[(v >> (60 - 4 * i)) & 15];
  out[16] = 0;
}

// The install root: `%LOCALAPPDATA%\cprime\<version>`, or the temp directory
// when there is no profile to write to.  `%CPRIME_HOME%`, when it is set, is the
// whole root - which is how a gate owns its install and how a machine puts the
// unpack somewhere it chose.  One place decides, so the unpack and
// `-print-search-dirs` can never disagree.
static void cprime_install_root(char* out, u64 cap) {
  static char base[1024];
  u32 n = GetEnvironmentVariableA("CPRIME_HOME", base, sizeof(base));
  if (n && n < sizeof(base)) {
    u64 k = 0;
    while (base[k] && k + 1 < cap) { out[k] = base[k]; k++; }
    out[k] = 0;
    return;
  }
  n = GetEnvironmentVariableA("LOCALAPPDATA", base, sizeof(base));
  if (!n || n >= sizeof(base)) {
    u32 t = GetTempPathA(sizeof(base), base);
    if (!t || t >= sizeof(base)) {
      base[0] = '.';
      base[1] = 0;
      n = 1;
    }
  }
  char leaf[64];
  u64 k = 0;
  cstr pre = "cprime/";
  for (u64 i = 0; pre[i] && k + 1 < sizeof(leaf); i++) leaf[k++] = pre[i];
  for (u64 i = 0; CPRIME_VERSION_STR[i] && k + 1 < sizeof(leaf); i++) leaf[k++] = CPRIME_VERSION_STR[i];
  leaf[k] = 0;
  cprime_path_join(base, leaf, out, cap);
}

// Create every directory on the way to `path`.  `self` says whether `path`
// itself is a directory to create (the install root) or the file that will be
// written into the last directory (a header under it) - creating a directory
// named after a file is not a mistake to make quietly.
static void cprime_mkdirs(cstr path, int self) {
  char acc[1024];
  u64 k = 0;
  for (u64 i = 0; path[i] && k + 1 < sizeof(acc); i++) {
    acc[k++] = path[i];
    if (path[i] == '/' || path[i] == '\\') {
      acc[k] = 0;
      CreateDirectoryA(acc, 0);
    }
  }
  if (self && k) {
    acc[k] = 0;
    CreateDirectoryA(acc, 0);
  }
}

// The payload's own description, read from the running image.  Returns 0 when
// this image carries none - which is the normal case for a build in the tree.
struct CprimePackInfo {
  u64 dir_off;
  u64 dir_len;
  u64 pay_off;
  u64 pay_len;
  u64 digest;
  u32 nfiles;
};

static int cprime_pack_info(CprimePackInfo* info) {
  handle h = CreateFileA(cprime_self_path(), CPRIME_ACCESS_READ, CPRIME_SHARE_READ, 0,
                         CPRIME_OPEN_EXISTING, CPRIME_ATTR_NORMAL, 0);
  if ((u64)h == CPRIME_INVALID_HANDLE) return 0;
  i64 size = 0;
  if (!GetFileSizeEx(h, &size) || size < CPRIME_PACK_FOOTER) { CloseHandle(h); return 0; }
  i64 at = 0;
  if (!SetFilePointerEx(h, (i64)(size - CPRIME_PACK_FOOTER), &at, CPRIME_FILE_BEGIN)) {
    CloseHandle(h);
    return 0;
  }
  u8 f[CPRIME_PACK_FOOTER];
  u32 got = 0;
  if (!ReadFile(h, f, CPRIME_PACK_FOOTER, &got, 0) || got != CPRIME_PACK_FOOTER) {
    CloseHandle(h);
    return 0;
  }
  CloseHandle(h);
  for (u32 i = 0; i < 8; i++) if (f[i] != (u8)CPRIME_PACK_MAGIC[i]) return 0;
  info->nfiles = cprime_le32(f + 12);
  info->dir_len = cprime_le32(f + 16);
  info->dir_off = cprime_le64(f + 24);
  info->pay_len = cprime_le64(f + 32);
  info->digest = cprime_le64(f + 40);
  if (info->pay_len < info->dir_len) return 0;
  info->pay_off = info->dir_off - (info->pay_len - info->dir_len);
  if (info->dir_off + info->dir_len + CPRIME_PACK_FOOTER != (u64)size) return 0;
  return 1;
}

// Unpack the payload if this image has one and the install is not already
// complete.  Returns the include directory to search, or 0 when the image
// carries no payload.
static cstr cprime_install_include(cstr* diag) {
  static char root[1024];
  static char inc[1024];
  static char ready[1024];
  *diag = 0;

  CprimePackInfo info;
  if (!cprime_pack_info(&info)) return 0;

  cprime_install_root(root, sizeof(root));
  cprime_path_join(root, "include", inc, sizeof(inc));
  cprime_path_join(root, ".ready", ready, sizeof(ready));
  // The marker is the *digest* of the payload that was unpacked, so a different
  // packed image - a newer one, or the same version carrying different headers -
  // refreshes the install instead of reusing it.  A marker that does not match,
  // or that a half-finished unpack left behind, is simply not a match.
  {
    char want[17];
    cprime_hex64(want, info.digest);
    CprimeBytes have;
    if (cprime_read_file(ready, &have)) {
      int same = (have.len >= 16) && cprime_eq_n((cstr)have.data, want, 16);
      VirtualFree(have.data, 0, CPRIME_MEM_RELEASE);
      if (same) return inc;
    }
  }

  handle h = CreateFileA(cprime_self_path(), CPRIME_ACCESS_READ, CPRIME_SHARE_READ, 0,
                         CPRIME_OPEN_EXISTING, CPRIME_ATTR_NORMAL, 0);
  if ((u64)h == CPRIME_INVALID_HANDLE) { *diag = "cannot reopen the running image"; return 0; }

  CprimeBytes dir;
  dir.data = (u8*)VirtualAlloc(0, info.dir_len + 1, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                               CPRIME_PAGE_READWRITE);
  if (!dir.data) { CloseHandle(h); *diag = "no memory for the payload directory"; return 0; }
  i64 at = 0;
  SetFilePointerEx(h, (i64)info.dir_off, &at, CPRIME_FILE_BEGIN);
  u32 got = 0;
  if (!ReadFile(h, dir.data, (u32)info.dir_len, &got, 0) || got != info.dir_len) {
    CloseHandle(h);
    VirtualFree(dir.data, 0, CPRIME_MEM_RELEASE);
    *diag = "the payload directory is truncated";
    return 0;
  }

  cprime_mkdirs(root, 1);
  cprime_mkdirs(inc, 1);

  u64 digest = 1469598103934665603ull;
  u64 p = 0;
  u8* fbuf = 0;
  u64 fcap = 0;
  int ok = 1;
  for (u32 i = 0; i < info.nfiles && ok; i++) {
    if (p + 16 > info.dir_len) { ok = 0; break; }
    u32 nl = cprime_le32(dir.data + p);
    u32 dl = cprime_le32(dir.data + p + 4);
    u64 off = cprime_le64(dir.data + p + 8);
    p += 16;
    if (p + nl > info.dir_len) { ok = 0; break; }
    char name[512];
    u64 k = 0;
    for (u32 q = 0; q < nl && k + 1 < sizeof(name); q++) name[k++] = (char)dir.data[p + q];
    name[k] = 0;
    p += nl;
    if (off < info.pay_off || off + dl > info.pay_off + info.pay_len) { ok = 0; break; }
    if (dl > fcap) {
      if (fbuf) VirtualFree(fbuf, 0, CPRIME_MEM_RELEASE);
      fcap = dl < 4096 ? 4096 : dl;
      fbuf = (u8*)VirtualAlloc(0, fcap, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                               CPRIME_PAGE_READWRITE);
      if (!fbuf) { ok = 0; break; }
    }
    SetFilePointerEx(h, (i64)off, &at, CPRIME_FILE_BEGIN);
    if (!ReadFile(h, fbuf, dl, &got, 0) || got != dl) { ok = 0; break; }
    for (u32 q = 0; q < dl; q++) { digest ^= fbuf[q]; digest *= 1099511628211ull; }
    char path[1024];
    cprime_path_join(root, name, path, sizeof(path));
    cprime_mkdirs(path, 0);
    if (!cprime_write_file(path, fbuf, dl)) { ok = 0; break; }
  }

  // The directory's own bytes are the tail of the digest the footer records.
  if (ok) for (u64 i = 0; i < info.dir_len; i++) { digest ^= dir.data[i]; digest *= 1099511628211ull; }

  CloseHandle(h);
  if (fbuf) VirtualFree(fbuf, 0, CPRIME_MEM_RELEASE);
  VirtualFree(dir.data, 0, CPRIME_MEM_RELEASE);

  if (!ok) { *diag = "the payload could not be unpacked"; return 0; }
  if (digest != info.digest) { *diag = "the payload does not match its digest"; return 0; }
  {
    char mark[17];
    cprime_hex64(mark, info.digest);
    cprime_write_file(ready, mark, 16);
  }
  return inc;
}

// `-print-search-dirs`: where the compiler looks, and why.  The image-relative
// directories come first because a build in the tree keeps its own headers;
// the install directory is what a packed image falls back to.
static void cprime_print_search_dirs(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  static char exe[1024];
  static char dir[1024];
  static char up[1024];
  static char sub[1024];
  static char root[1024];
  static char inc[1024];

  cprime_ws(o, "cprime "); cprime_ws(o, CPRIME_VERSION_STR); cprime_ws(o, "\r\n");
  cprime_install_root(root, sizeof(root));
  cprime_ws(o, "install: "); cprime_ws(o, root); cprime_ws(o, "\r\n");
  cprime_ws(o, "include:\r\n");

  {
    cstr self = cprime_self_path();
    u64 i = 0;
    for (; self[i] && i + 1 < sizeof(exe); i++) exe[i] = self[i];
    exe[i] = 0;
  }
  cprime_path_dir(exe, dir, sizeof(dir));
  cprime_path_join(dir, "include", sub, sizeof(sub));
  cprime_ws(o, "  "); cprime_ws(o, sub); cprime_ws(o, "  (beside the image)\r\n");

  u64 dn = cprime_len(dir);
  while (dn > 0 && (dir[dn - 1] == '\\' || dir[dn - 1] == '/')) dn--;
  while (dn > 0 && dir[dn - 1] != '\\' && dir[dn - 1] != '/') dn--;
  while (dn > 0 && (dir[dn - 1] == '\\' || dir[dn - 1] == '/')) dn--;
  if (dn >= sizeof(up)) dn = sizeof(up) - 1;
  for (u64 i = 0; i < dn; i++) up[i] = dir[i];
  up[dn] = 0;
  cprime_path_join(up, "include", sub, sizeof(sub));
  cprime_ws(o, "  "); cprime_ws(o, sub); cprime_ws(o, "  (one level up)\r\n");
  cprime_ws(o, "  include  (the working directory)\r\n");

  CprimePackInfo info;
  if (cprime_pack_info(&info)) {
    // The report is also a first use: a packed image unpacks here, so the line
    // below says what is really on disk rather than what will be.
    cstr diag = 0;
    cprime_install_include(&diag);
    cprime_path_join(root, "include", inc, sizeof(inc));
    cprime_ws(o, "  "); cprime_ws(o, inc); cprime_ws(o, "  (unpacked payload)\r\n");
    cprime_ws(o, "payload: ");
    cprime_write_u64(o, info.nfiles);
    cprime_ws(o, " files, ");
    cprime_write_u64(o, info.pay_len);
    cprime_ws(o, " bytes\r\n");
    if (diag) { cprime_ws(o, "payload: "); cprime_ws(o, diag); cprime_ws(o, "\r\n"); }
  } else {
    cprime_ws(o, "payload: none (this image is not packed)\r\n");
  }

  static char sys[512];
  u32 sd = GetSystemDirectoryA(sys, sizeof(sys));
  cprime_ws(o, "libraries:\r\n");
  cprime_ws(o, "  ");
  if (sd && sd < sizeof(sys)) cprime_ws(o, sys);
  cprime_ws(o, "  (a -l<name> resolves against <name>.dll here, so no import library is shipped)\r\n");
}
