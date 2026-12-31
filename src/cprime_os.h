// cprime - the operating-system surface.
//
// This is the whole external surface of the compiler: the handful of kernel32
// calls cprime declares for itself.  Nothing is #included and nothing is reused,
// and nothing is linked beyond these imports - there is no C runtime underneath
// this file, so no code here may assume one exists.
//
// Host: Windows x64, Microsoft ABI.  The ELF half of this surface lands with
// the second object writer in Phase 2 (see plan.md).

// --- the types -------------------------------------------------------------

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef long long          i64;
typedef int                i32;
typedef void*              handle;
typedef const char*        cstr;

// The shared headers are consumed by the C compiler and by the C++ gate
// runner.  A C++ declaration has to keep C linkage so it names the same import.
#ifdef __cplusplus
#define CPRIME_EXTERN_C_BEGIN extern "C" {
#define CPRIME_EXTERN_C_END   }
#else
#define CPRIME_EXTERN_C_BEGIN
#define CPRIME_EXTERN_C_END
#endif

// --- the constants ---------------------------------------------------------

// C enumerators have the range of int even when an initializer is unsigned.
// API masks that do not fit stay macros, which are valid constant expressions
// in both implementation languages.
#define CPRIME_STD_IN  0xFFFFFFF6u
#define CPRIME_STD_OUT 0xFFFFFFF5u
#define CPRIME_STD_ERR 0xFFFFFFF4u

#define CPRIME_ACCESS_READ    0x80000000u
#define CPRIME_SHARE_READ     0x00000001u
#define CPRIME_OPEN_EXISTING  3u
#define CPRIME_ATTR_NORMAL    0x00000080u
#define CPRIME_MEM_COMMIT     0x00001000u
#define CPRIME_MEM_RESERVE    0x00002000u
#define CPRIME_MEM_RELEASE    0x00008000u
#define CPRIME_PAGE_READWRITE 0x00000004u
#define CPRIME_INVALID_HANDLE 0xFFFFFFFFFFFFFFFFull
#define CPRIME_ERROR_ACCESS_DENIED      5u
#define CPRIME_ERROR_HANDLE_EOF   38u
#define CPRIME_ERROR_SHARING_VIOLATION 32u
#define CPRIME_ERROR_BROKEN_PIPE 109u

// --- the imports -----------------------------------------------------------

CPRIME_EXTERN_C_BEGIN
handle GetStdHandle(u32 which);
int    WriteFile(handle h, const void* buf, u32 n, u32* wrote, void* ov);
int    ReadFile(handle h, void* buf, u32 n, u32* got, void* ov);
u32    GetLastError(void);
handle CreateFileA(cstr name, u32 access, u32 share, void* sa, u32 disp,
                   u32 flags, handle proto);
int    CloseHandle(handle h);
int    GetFileSizeEx(handle h, i64* size);
void*  VirtualAlloc(void* at, u64 bytes, u32 type, u32 protect);
int    VirtualFree(void* at, u64 bytes, u32 type);
int    VirtualProtect(void* at, u64 bytes, u32 protect, u32* old);
int    FlushInstructionCache(handle proc, const void* at, u64 bytes);
void   ExitProcess(u32 code);
cstr   GetCommandLineA(void);
int    QueryPerformanceCounter(i64* c);
int    QueryPerformanceFrequency(i64* f);
u64    GetTickCount64(void);
u32    GetCurrentProcessId(void);
u32    GetCurrentDirectoryA(u32 cap, char* buf);
u32    GetModuleFileNameA(handle mod, char* buf, u32 cap);
u32    GetSystemDirectoryA(char* buf, u32 cap);
u32    GetTempPathA(u32 cap, char* buf);
int    DeleteFileA(cstr path);
handle LoadLibraryA(cstr name);
void*  GetProcAddress(handle mod, cstr name);
handle GetModuleHandleA(cstr name);
// The installer's half of the surface (`-pack`, and the first-use unpack): the
// payload is read from the running image and written under %LOCALAPPDATA%, so it
// needs a seek, a directory, and the environment.
int    SetFilePointerEx(handle h, i64 dist, i64* new_pos, u32 method);
u32    GetEnvironmentVariableA(cstr name, char* buf, u32 cap);
int    CreateDirectoryA(cstr path, void* sa);
CPRIME_EXTERN_C_END

enum { CPRIME_FILE_BEGIN = 0u, CPRIME_FILE_END = 2u, CPRIME_ATTR_DIRECTORY = 0x10u };

// The directory-walk record, laid out to the host's documented shape (the same
// one tools/run.cpp uses for its corpus walks).
typedef struct CprimeFileTime { u32 lo; u32 hi; } CprimeFileTime;

typedef struct CprimeFindData {
  u32        attrs;
  CprimeFileTime created;
  CprimeFileTime accessed;
  CprimeFileTime written;
  u32        size_hi;
  u32        size_lo;
  u32        reserved0;
  u32        reserved1;
  char       name[260];
  char       alt[14];
} CprimeFindData;

CPRIME_EXTERN_C_BEGIN
handle FindFirstFileA(cstr pattern, CprimeFindData* data);
int    FindNextFileA(handle find, CprimeFindData* data);
int    FindClose(handle find);
CPRIME_EXTERN_C_END

// --- processes -------------------------------------------------------------
//
// `-run` executes what it just built, so the driver needs CreateProcess and the
// two handles back.  The structs are laid out to the host's documented shape,
// which is why the reserved fields are spelled out rather than padded silently.

typedef struct CprimeSecurity {
  u32   n_length;
  void* descriptor;
  int   inherit;
} CprimeSecurity;

typedef struct CprimeStartupInfo {
  u32   cb;
  cstr  reserved;
  cstr  desktop;
  cstr  title;
  u32   x, y, x_size, y_size, x_chars, y_chars, fill, flags;
  u16   show, reserved2;
  u8*   reserved2_ptr;
  handle std_in, std_out, std_err;
} CprimeStartupInfo;

typedef struct CprimeProcessInfo {
  handle process;
  handle thread;
  u32    pid;
  u32    tid;
} CprimeProcessInfo;


CPRIME_EXTERN_C_BEGIN
int CreateProcessA(cstr app, char* line, CprimeSecurity* proc_attrs,
                   CprimeSecurity* thread_attrs, int inherit, u32 flags, void* env,
                   cstr cwd, CprimeStartupInfo* si, CprimeProcessInfo* pi);
u32 WaitForSingleObject(handle h, u32 ms);
int GetExitCodeProcess(handle h, u32* code);
#ifdef CPRIME_LINUX_HOST
int CprimeSetExecutableA(cstr path);
#endif
CPRIME_EXTERN_C_END

typedef struct CprimeSystemTime {
  u16 year, month, day_of_week, day;
  u16 hour, minute, second, millis;
} CprimeSystemTime;

CPRIME_EXTERN_C_BEGIN
void GetLocalTime(CprimeSystemTime* t);
CPRIME_EXTERN_C_END

enum {
  CPRIME_CREATE_ALWAYS          = 2,
  CPRIME_ACCESS_WRITE           = 0x40000000,
  CPRIME_PAGE_EXECUTE_READ      = 0x20,
  CPRIME_PAGE_EXECUTE_READWRITE = 0x40
};

#define CPRIME_INFINITE 0xFFFFFFFFu

// --- strings ---------------------------------------------------------------

static u64 cprime_len(cstr s) {
  u64 n = 0;
  while (s[n]) n++;
  return n;
}

static int cprime_eq_slow(cstr a, cstr b) {
  // The first byte before the loop: a scope walk compares a name against every
  // symbol in the scope, and nearly all of those differ at the first letter.
  // The profile put this pair of functions at 18% of leaf samples (G7.1), so the
  // rejection that costs one load matters at every call site.
  if (a[0] != b[0]) return 0;
  u64 i = 0;
  for (;;) {
    if (a[i] != b[i]) return 0;
    if (!a[i]) return 1;
    i++;
  }
}

// The rejection is the common case - a scope walk compares a name against every
// symbol in the scope and almost all of them differ at the first letter - so it
// is an expression here rather than a call, and only a candidate that survives
// it reaches the function.  The compiler cprime ships from does not inline, and
// this pair was 18% of leaf samples; two loads and a compare cost less than the
// call that used to carry them.
#define cprime_eq(a, b) ((void)0, ((a)[0] != (b)[0]) ? 0 : cprime_eq_slow((a), (b)))

static int cprime_eq_n_slow(cstr a, cstr b, u64 n) {
  for (u64 i = 0; i < n; i++) {
    if (a[i] != b[i]) return 0;
    if (!a[i]) return 0;
  }
  return 1;
}

#define cprime_eq_n(a, b, n) \
  ((void)0, ((n) && (a)[0] != (b)[0]) ? 0 : cprime_eq_n_slow((a), (b), (n)))

static int cprime_starts(cstr s, cstr pre) {
  u64 i = 0;
  while (pre[i]) {
    if (s[i] != pre[i]) return 0;
    i++;
  }
  return 1;
}

static int cprime_find_char(cstr s, char c, u64 from, u64* at) {
  for (u64 i = from; s[i]; i++) {
    if (s[i] == c) { *at = i; return 1; }
  }
  return 0;
}

// --- writing ---------------------------------------------------------------
//
// The newline is written as CRLF: cprime writes to a console handle as often as
// to a pipe, and a bare LF leaves the cursor mid-line on a console.

static void cprime_write(handle h, const void* p, u64 n) {
  const u8* b = (const u8*)p;
  u64 done = 0;
  while (done < n) {
    u32 want = (u32)((n - done) > 0x40000000ull ? 0x40000000ull : (n - done));
    u32 wrote = 0;
    if (!WriteFile(h, b + done, want, &wrote, 0) || wrote == 0) return;
    done += wrote;
  }
}

// Writes a literal.  cprime_len() folds at compile time, so this is the plain
// write with the length supplied - never a length counted by hand.
static void cprime_ws(handle h, cstr s) {
  cprime_write(h, s, cprime_len(s));
}

static void cprime_line(handle h, cstr s) {
  cprime_ws(h, s);
  cprime_ws(h, "\r\n");
}

static void cprime_write_raw_line(handle h, cstr s) {
  cprime_ws(h, s);
  cprime_ws(h, "\n");
}

static void cprime_write_u64(handle h, u64 v) {
  char buf[24];
  u64 i = 24;
  if (v == 0) {
    buf[--i] = '0';
  } else {
    while (v) { buf[--i] = (char)('0' + (u32)(v % 10)); v /= 10; }
  }
  cprime_write(h, buf + i, 24 - i);
}

static void cprime_write_hex(handle h, u64 v, u32 digits) {
  char buf[16];
  for (u32 i = 0; i < 16; i++) buf[i] = "0123456789abcdef"[(v >> (60 - 4 * i)) & 15];
  cprime_write(h, buf + (16 - digits), digits);
}

// The rig's content digest.  It is an FNV-1a 64 over the bytes, named as such
// wherever it is printed: it answers "did these two runs produce the same
// bytes", which is the whole question a gate asks of an artifact.
static u64 cprime_digest(const void* p, u64 n) {
  const u8* b = (const u8*)p;
  u64 h = 1469598103934665603ull;
  for (u64 i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; }
  return h;
}

// --- files -----------------------------------------------------------------

typedef struct CprimeBytes {
  u8*  data;
  u64  len;
  u64  cap;
} CprimeBytes;

// Reads a whole file into a fresh allocation.  Returns 0 on failure, with no
// message: the caller owns the diagnostic (it knows the file's role).
static int cprime_read_file(cstr path, CprimeBytes* out) {
  out->data = 0;
  out->len = 0;
  out->cap = 0;

  handle h = CreateFileA(path, CPRIME_ACCESS_READ, CPRIME_SHARE_READ, 0,
                         CPRIME_OPEN_EXISTING, CPRIME_ATTR_NORMAL, 0);
  if ((u64)h == CPRIME_INVALID_HANDLE) return 0;

  i64 size = 0;
  if (!GetFileSizeEx(h, &size) || size < 0) { CloseHandle(h); return 0; }

  u64 cap = (u64)size + 1;
  u8* mem = (u8*)VirtualAlloc(0, cap, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  if (!mem) { CloseHandle(h); return 0; }

  u64 done = 0;
  while (done < (u64)size) {
    u32 got = 0;
    u32 want = (u32)(((u64)size - done) > 0x40000000ull
                       ? 0x40000000ull : ((u64)size - done));
    if (!ReadFile(h, mem + done, want, &got, 0) || got == 0) break;
    done += got;
  }
  CloseHandle(h);

  mem[done] = 0;
  out->data = mem;
  out->len = done;
  out->cap = cap;
  return 1;
}

// Reads stdin to EOF into a growing allocation.  Command-line tools use `-` as
// the input spelling; the stream has no size to query, so start small and
// double through VirtualAlloc as data arrives.
static int cprime_read_stdin(CprimeBytes* out) {
  out->data = 0;
  out->len = 0;
  out->cap = 0;

  handle h = GetStdHandle(CPRIME_STD_IN);
  if ((u64)h == CPRIME_INVALID_HANDLE) return 0;

  static u8 chunk[8192];
  for (;;) {
    u32 got = 0;
    if (!ReadFile(h, chunk, sizeof(chunk), &got, 0)) {
      u32 e = GetLastError();
      if (e == CPRIME_ERROR_BROKEN_PIPE || e == CPRIME_ERROR_HANDLE_EOF) break;
      if (out->data) VirtualFree(out->data, 0, CPRIME_MEM_RELEASE);
      out->data = 0;
      out->len = 0;
      out->cap = 0;
      return 0;
    }
    if (!got) break;
    if (out->len + got > out->cap) {
      u64 cap = out->cap ? out->cap * 2 : 65536;
      while (cap < out->len + got) cap *= 2;
      u8* grown = (u8*)VirtualAlloc(0, cap, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                                    CPRIME_PAGE_READWRITE);
      if (!grown) {
        if (out->data) VirtualFree(out->data, 0, CPRIME_MEM_RELEASE);
        out->data = 0;
        out->len = 0;
        out->cap = 0;
        return 0;
      }
      for (u64 i = 0; i < out->len; i++) grown[i] = out->data[i];
      if (out->data) VirtualFree(out->data, 0, CPRIME_MEM_RELEASE);
      out->data = grown;
      out->cap = cap;
    }
    for (u32 i = 0; i < got; i++) out->data[out->len++] = chunk[i];
  }
  if (!out->data) {
    out->data = (u8*)VirtualAlloc(0, 1, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                                  CPRIME_PAGE_READWRITE);
    if (!out->data) return 0;
    out->cap = 1;
  }
  return 1;
}

// A cheap "is there a file here": opening and closing is enough, and the caller
// only needs to decide whether to report a readable-file diagnostic.
static int cprime_file_exists(cstr path) {
  handle h = CreateFileA(path, CPRIME_ACCESS_READ, CPRIME_SHARE_READ, 0,
                         CPRIME_OPEN_EXISTING, CPRIME_ATTR_NORMAL, 0);
  if ((u64)h == CPRIME_INVALID_HANDLE) return 0;
  CloseHandle(h);
  return 1;
}

// Writes a whole file, creating or truncating it.  The driver's only writes are
// an object file, an executable image, and the preprocessed text, so one
// straight loop over the bytes is the whole requirement.
static int cprime_write_file(cstr path, const void* data, u64 n) {
  handle h = (handle)CPRIME_INVALID_HANDLE;
  // A just-written image can briefly be held by a Windows scanner or client.
  // Retry only the two transient lock errors for a bounded 100 ms total; a
  // genuinely read-only or invalid path still fails immediately.
  for (u32 attempt = 0; attempt < 50; attempt++) {
    h = CreateFileA(path, CPRIME_ACCESS_WRITE, 0, 0, CPRIME_CREATE_ALWAYS,
                    CPRIME_ATTR_NORMAL, 0);
    if ((u64)h != CPRIME_INVALID_HANDLE) break;
    u32 e = GetLastError();
    if (e != CPRIME_ERROR_SHARING_VIOLATION && e != CPRIME_ERROR_ACCESS_DENIED) return 0;
    u64 until = GetTickCount64() + 2;
    while (GetTickCount64() < until) { }
  }
  if ((u64)h == CPRIME_INVALID_HANDLE) return 0;
  const u8* b = (const u8*)data;
  u64 done = 0;
  while (done < n) {
    u32 wrote = 0;
    u32 want = (u32)((n - done) > 0x40000000ull ? 0x40000000ull : (n - done));
    if (!WriteFile(h, b + done, want, &wrote, 0) || wrote == 0) break;
    done += wrote;
  }
  CloseHandle(h);
  return done == n;
}

// --- paths -----------------------------------------------------------------
//
// Paths are plain byte strings with the host's separators; the compiler's own
// include search and the driver's output naming are the only users.

// The length of the directory part of a path, excluding the separator, or 0
// when the path has none.
static u64 cprime_path_dir_len(cstr path) {
  u64 last = 0;
  u64 i = 0;
  u64 sep = 0;
  for (; path[i]; i++) {
    if (path[i] == '/' || path[i] == '\\') { sep = i; }
  }
  last = sep;
  return last;
}

// Copies the directory part of `path` into `out` (with a trailing separator),
// or "." when the path has no directory part.
static void cprime_path_dir(cstr path, char* out, u64 cap) {
  u64 n = cprime_path_dir_len(path);
  if (n == 0) {
    if (cap > 2) { out[0] = '.'; out[1] = 0; }
    return;
  }
  u64 m = 0;
  while (m < n && m + 1 < cap) { out[m] = path[m]; m++; }
  if (m + 1 < cap) out[m++] = '/';
  out[m] = 0;
}

// True when the file name part of `path` ends in `ext` (".cpp").
static int cprime_path_has_ext(cstr path, cstr ext) {
  u64 n = cprime_len(path);
  u64 m = cprime_len(ext);
  if (n < m) return 0;
  return cprime_eq_n(path + (n - m), ext, m);
}

// Replaces the extension of `path` with `ext` (which starts with a dot),
// writing the result into `out`.  Used to name the object beside the source.
static void cprime_path_set_ext(cstr path, cstr ext, char* out, u64 cap) {
  u64 n = cprime_len(path);
  u64 base = n;
  u64 i = n;
  while (i > 0) {
    char c = path[i - 1];
    if (c == '/' || c == '\\') break;
    if (c == '.') base = i - 1;
    i--;
  }
  if (base == n) base = n;
  u64 m = 0;
  while (m < base && m + 1 < cap) { out[m] = path[m]; m++; }
  for (u64 k = 0; ext[k] && m + 1 < cap; k++) out[m++] = ext[k];
  out[m] = 0;
}

static void cprime_path_join(cstr dir, cstr name, char* out, u64 cap) {
  u64 m = 0;
  while (dir[m] && m + 1 < cap) { out[m] = dir[m]; m++; }
  if (m > 0 && dir[m - 1] != '/' && dir[m - 1] != '\\' && m + 1 < cap) {
    out[m++] = '/';
  }
  for (u64 k = 0; name[k] && m + 1 < cap; k++) out[m++] = name[k];
  out[m] = 0;
}
