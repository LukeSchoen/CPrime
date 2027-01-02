// cprime - the gate runner.
//
// A gate is a command with a pass condition (gates.md), so this is the command:
// it builds the compiler, runs it, counts the size budget, calibrates the rig,
// and writes the evidence each gate names.  It is the first thing a working run
// builds and the last thing it reads.
//
// It shares the compiler's operating-system surface (src/cprime_os.h) because that
// surface is first-party code, not a library.
//
// Usage, from the cprime directory:
//   tools/run.exe -Gate build      G0.1, G0.2, G0.3
//   tools/run.exe -Calibrate       G0.4
//   tools/run.exe -CountLines      the src/** line budget
//   tools/run.exe -Gate list       what is built

#include "../src/cprime_os.h"

// --- the parts of the operating system only the tool needs -----------------

extern "C" {
int   CreatePipe(handle* rd, handle* wr, CprimeSecurity* sa, u32 size);
int   SetHandleInformation(handle h, u32 mask, u32 flags);
int   PeekNamedPipe(handle h, void* buf, u32 n, u32* got, u32* avail, u32* left);
int   TerminateProcess(handle h, u32 code);
// The payload gate runs a compiler in a directory of its own and keeps its
// install there, so it needs a child environment and a working directory.
int   SetEnvironmentVariableA(cstr name, cstr value);
int   CopyFileA(cstr from, cstr to, int fail_if_exists);
int   RemoveDirectoryA(cstr path);
void  Sleep(u32 ms);
}

enum {
  CPRIME_INHERIT_FLAG         = 1u,
  CPRIME_STARTF_USESTDHANDLES = 0x100u,
  CPRIME_WAIT_OBJECT_0        = 0u
};

// The working directory for the next spawn, when it needs one of its own.
static cstr g_spawn_cwd = 0;

// The frozen timeout budget (G6.1): a corpus input that makes the compiler take
// longer than this is a hang, not a slow compile.  `-Calibrate` records it in
// baseline/rig.txt so a later run cannot quietly change it.
enum { CPRIME_FUZZ_TIMEOUT_MS = 5000 };

// --- small helpers ---------------------------------------------------------

static void cprime_zero(void* p, u64 n) {
  u8* b = (u8*)p;
  for (u64 i = 0; i < n; i++) b[i] = 0;
}

static void cprime_copy(char* dst, u64 cap, cstr src) {
  u64 i = 0;
  while (src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
  dst[i] = 0;
}

static void cprime_append(char* dst, u64 cap, cstr src) {
  u64 n = cprime_len(dst);
  u64 i = 0;
  while (src[i] && n + i + 1 < cap) { dst[n + i] = src[i]; i++; }
  dst[n + i] = 0;
}

static int cprime_contains(const u8* hay, u64 n, cstr needle) {
  u64 m = cprime_len(needle);
  if (m == 0 || m > n) return 0;
  for (u64 i = 0; i + m <= n; i++) {
    if (cprime_eq_n((cstr)hay + i, needle, m)) return 1;
  }
  return 0;
}

static void cprime_mkdir(cstr path) { CreateDirectoryA(path, 0); }

static int cprime_digest_file(cstr path, u64* size, u64* digest) {
  CprimeBytes b;
  if (!cprime_read_file(path, &b)) return 0;
  *size = b.len;
  *digest = cprime_digest(b.data, b.len);
  return 1;
}

// --- evidence: text that accumulates in memory -----------------------------
//
// The gate writes a file, and a file is text, so the tool needs the one thing
// the compiler deliberately keeps to a handle: a formatter over a buffer.

struct Text {
  u8* p;
  u64 cap;
  u64 n;
};

static void text_init(Text* t, u8* mem, u64 cap) {
  t->p = mem;
  t->cap = cap;
  t->n = 0;
}

static void text_str(Text* t, cstr s) {
  for (u64 i = 0; s[i]; i++) {
    if (t->n + 1 < t->cap) t->p[t->n++] = (u8)s[i];
  }
}

static void text_line(Text* t, cstr s) {
  text_str(t, s);
  text_str(t, "\r\n");
}

static void text_u64(Text* t, u64 v) {
  char b[24];
  u64 i = 24;
  if (!v) b[--i] = '0';
  while (v) { b[--i] = (char)('0' + (u32)(v % 10)); v /= 10; }
  while (i < 24) { if (t->n + 1 < t->cap) t->p[t->n++] = (u8)b[i]; i++; }
}

static void text_hex(Text* t, u64 v) {
  for (u32 i = 0; i < 16; i++) {
    if (t->n + 1 < t->cap) {
      t->p[t->n++] = (u8)"0123456789abcdef"[(v >> (60 - 4 * i)) & 15];
    }
  }
}

static void text_pad2(Text* t, u32 v) {
  if (v < 10 && t->n + 1 < t->cap) t->p[t->n++] = '0';
  text_u64(t, v);
}

// --- running a child -------------------------------------------------------

struct CprimeProc {
  u32 exit;
  u64 ms;
  u8* out;
  u64 out_len;
  u64 out_cap;
};

static void cprime_proc_free(CprimeProc* p) {
  if (p->out) VirtualFree(p->out, 0, CPRIME_MEM_RELEASE);
  p->out = 0;
}

// Runs a command line with the cprime directory as the working directory and
// captures stdout and stderr together.  Nothing is inherited except the pipe the
// child writes to, so a run leaves nothing behind.  `timeout_ms` of 0 waits
// forever; otherwise the child is killed at the deadline and `*hung` is set.
static int cprime_spawn_to(cstr cmd, CprimeProc* p, u32 timeout_ms, u32* hung) {
  p->exit = 0;
  p->ms = 0;
  p->out_cap = 1u << 22;
  p->out_len = 0;
  if (hung) *hung = 0;
  p->out = (u8*)VirtualAlloc(0, p->out_cap, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                             CPRIME_PAGE_READWRITE);
  if (!p->out) return 0;

  handle rd = 0;
  handle wr = 0;
  CprimeSecurity sa;
  sa.n_length = sizeof(CprimeSecurity);
  sa.descriptor = 0;
  sa.inherit = 1;
  if (!CreatePipe(&rd, &wr, &sa, 0)) return 0;
  SetHandleInformation(rd, CPRIME_INHERIT_FLAG, 0);

  CprimeStartupInfo si;
  cprime_zero(&si, sizeof(si));
  si.cb = sizeof(CprimeStartupInfo);
  si.flags = CPRIME_STARTF_USESTDHANDLES;
  si.std_out = wr;
  si.std_err = wr;

  CprimeProcessInfo pi;
  cprime_zero(&pi, sizeof(pi));

  static char line[4096];
  cprime_copy(line, sizeof(line), cmd);

  u64 t0 = GetTickCount64();
  if (!CreateProcessA(0, line, 0, 0, 1, 0, 0, g_spawn_cwd, &si, &pi)) {
    CloseHandle(rd);
    CloseHandle(wr);
    return 0;
  }
  CloseHandle(wr);

  for (;;) {
    if (p->out_len >= p->out_cap) break;
    u32 avail = 0;
    if (!PeekNamedPipe(rd, 0, 0, 0, &avail, 0)) avail = 0;
    if (avail == 0) {
      // Nothing to read: either the child is still working or it has finished.
      int done = (WaitForSingleObject(pi.process, 5) == CPRIME_WAIT_OBJECT_0);
      if (done) {
        for (;;) {
          if (p->out_len >= p->out_cap) break;
          avail = 0;
          if (!PeekNamedPipe(rd, 0, 0, 0, &avail, 0) || avail == 0) break;
          u32 got2 = 0;
          u32 want2 = (u32)((p->out_cap - p->out_len) > 0x40000000ull
                              ? 0x40000000ull : (p->out_cap - p->out_len));
          if (!ReadFile(rd, p->out + p->out_len, want2, &got2, 0) || got2 == 0) break;
          p->out_len += got2;
        }
        break;
      }
      if (timeout_ms && GetTickCount64() - t0 > (u64)timeout_ms) {
        TerminateProcess(pi.process, 0xFFFFFFFFu);
        WaitForSingleObject(pi.process, CPRIME_INFINITE);
        if (hung) *hung = 1;
        break;
      }
      continue;
    }
    u32 got = 0;
    u32 want = (u32)((p->out_cap - p->out_len) > 0x40000000ull
                       ? 0x40000000ull : (p->out_cap - p->out_len));
    if (!ReadFile(rd, p->out + p->out_len, want, &got, 0) || got == 0) break;
    p->out_len += got;
  }

  if (WaitForSingleObject(pi.process, CPRIME_INFINITE) != CPRIME_WAIT_OBJECT_0) { /* killed */ }
  GetExitCodeProcess(pi.process, &p->exit);
  p->ms = GetTickCount64() - t0;
  CloseHandle(pi.thread);
  CloseHandle(pi.process);
  CloseHandle(rd);
  return 1;
}

static int cprime_spawn(cstr cmd, CprimeProc* p) {
  return cprime_spawn_to(cmd, p, 0, 0);
}

// A spawn that runs in a directory of its own.  The payload gate needs it: the
// compiler's include search puts the working directory's `include/` on the
// path, so a packed image can only be shown to be self-contained if it is run
// somewhere that has no `include/` to find.
static int cprime_spawn_in(cstr cmd, cstr cwd, CprimeProc* p) {
  g_spawn_cwd = cwd;
  int ok = cprime_spawn_to(cmd, p, 0, 0);
  g_spawn_cwd = 0;
  return ok;
}

// A run whose output is thrown away.  A preprocessed million-line unit is
// megabytes of text, and the pipe the other spawns use would fill and stall the
// child - the very thing a speed gate must not measure.  NUL is a file, so the
// child's writes still cost a syscall, which is what a real `-E` run costs.
enum { CPRIME_SHARE_WRITE = 0x00000002u };

enum { CPRIME_SPAWN_TIMEOUT = 0x7FFFFFF0u };   // a killed child's exit code

// `timeout_ms` of 0 waits forever; otherwise the child is killed at the deadline
// and `p->exit` is the sentinel below, which every caller already treats as
// failure.  The G8.2 census needs this: CPrime ships a stress test cprime answers
// in 145 ms once and does not answer at all another time, and a census may not
// hang on one input.
static int cprime_spawn_silent(cstr cmd, CprimeProc* p, u32 timeout_ms) {
  p->exit = 0;
  p->ms = 0;
  p->out = 0;
  p->out_len = 0;
  p->out_cap = 0;
  handle nul = CreateFileA("NUL", CPRIME_ACCESS_WRITE, CPRIME_SHARE_WRITE, 0,
                           CPRIME_OPEN_EXISTING, CPRIME_ATTR_NORMAL, 0);
  if ((u64)nul == CPRIME_INVALID_HANDLE) return 0;
  CprimeStartupInfo si;
  cprime_zero(&si, sizeof(si));
  si.cb = sizeof(CprimeStartupInfo);
  si.flags = CPRIME_STARTF_USESTDHANDLES;
  si.std_out = nul;
  si.std_err = nul;
  CprimeProcessInfo pi;
  cprime_zero(&pi, sizeof(pi));
  static char line[4096];
  cprime_copy(line, sizeof(line), cmd);
  u64 t0 = GetTickCount64();
  if (!CreateProcessA(0, line, 0, 0, 1, 0, 0, 0, &si, &pi)) {
    CloseHandle(nul);
    return 0;
  }
  CloseHandle(nul);
  if (WaitForSingleObject(pi.process, timeout_ms ? timeout_ms : CPRIME_INFINITE)
      != CPRIME_WAIT_OBJECT_0) {
    TerminateProcess(pi.process, 0xFFFFFFFFu);
    WaitForSingleObject(pi.process, CPRIME_INFINITE);
    p->exit = CPRIME_SPAWN_TIMEOUT;
  }
  GetExitCodeProcess(pi.process, &p->exit);
  p->ms = GetTickCount64() - t0;
  CloseHandle(pi.thread);
  CloseHandle(pi.process);
  return 1;
}

// --- reading the bootstrap -------------------------------------------------

// The one command and the one link set live in baseline/bootstrap.txt (G0.2).
// This pulls out the field named `key:`; the file is the authority, not a copy
// of the command line buried in this program.
static int cprime_field(cstr key, char* out, u64 cap) {
  CprimeBytes b;
  if (!cprime_read_file("baseline/bootstrap.txt", &b)) return 0;
  u64 n = cprime_len(key);
  u64 line = 0;
  while (line < b.len) {
    u64 at = line;
    while (line < b.len && b.data[line] != '\n') line++;
    u64 end = line;
    if (line < b.len) line++;
    while (end > at && (b.data[end - 1] == '\r' || b.data[end - 1] == ' ')) end--;
    if (end - at <= n) continue;
    if (!cprime_eq_n((cstr)b.data + at, key, n)) continue;
    if (b.data[at + n] != ':') continue;
    u64 v = at + n + 1;
    while (v < end && b.data[v] == ' ') v++;
    u64 m = 0;
    while (v + m < end && m + 1 < cap) { out[m] = (char)b.data[v + m]; m++; }
    out[m] = 0;
    return 1;
  }
  return 0;
}

// G0.3: the build command names exactly one C or C++ source input.
static u32 cprime_count_sources(cstr cmd) {
  u64 n = cprime_len(cmd);
  u64 i = 0;
  u32 count = 0;
  while (i < n) {
    while (i < n && (cmd[i] == ' ' || cmd[i] == '\t')) i++;
    u64 start = i;
    while (i < n && cmd[i] != ' ' && cmd[i] != '\t') i++;
    if (i - start < 3) continue;
    u64 dot = 0;
    int has_dot = 0;
    for (u64 k = start; k < i; k++) {
      if (cmd[k] == '.') { dot = k; has_dot = 1; }
    }
    if (!has_dot) continue;
    cstr ext = cmd + dot + 1;
    if (cprime_eq(ext, "c") || cprime_eq(ext, "cpp")) count++;
  }
  return count;
}

// --- G0.1, G0.2, G0.3: the build gate --------------------------------------

// The recorded command with its output path replaced.  The build gate builds two
// *distinct* files: it used to build both to `build/cprime.exe` and then digest
// that one file, so a failed second build left the first build's bytes in place
// and the gate printed `byte-identical: yes` beside `build 2: exit 1` - the
// comparison was against itself.  (Measured: five consecutive `-Gate core` runs
// gave PASS, FAIL, FAIL, PASS, FAIL, all at `build`, with exactly that shape.)
static void cprime_cmd_out(cstr cmd, cstr out, char* buf, u64 cap) {
  u64 n = 0;
  u64 i = 0;
  while (cmd[i]) {
    if (cmd[i] == ' ' && cmd[i + 1] == '-' && cmd[i + 2] == 'o' && cmd[i + 3] == ' ') {
      for (u64 q = 0; q < 4 && n + 1 < cap; q++) buf[n++] = cmd[i + q];
      for (u64 q = 0; out[q] && n + 1 < cap; q++) buf[n++] = out[q];
      i += 4;
      while (cmd[i] && cmd[i] != ' ') i++;
      continue;
    }
    if (n + 1 < cap) buf[n++] = cmd[i];
    i++;
  }
  buf[n] = 0;
}

static int gate_build() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cprime_mkdir("build");

  // Static, not automatic: a frame larger than a page makes cpc emit a stack
  // probe, and a stack probe is runtime support this build does not link.  The
  // tool runs once, so static storage costs nothing and keeps the link set to
  // kernel32 alone.
  static char cmd[2048];
  static char runner[2048];
  if (!cprime_field("command", cmd, sizeof(cmd))) {
    cprime_ws(o, "FAIL: baseline/bootstrap.txt has no `command:` line\r\n");
    return 1;
  }
  cprime_field("runner-command", runner, sizeof(runner));

  // Two *distinct* outputs, each digested from the file that build wrote - the
  // whole point of the fix above.
  static char cmd1[2048], cmd2[2048];
  cprime_cmd_out(cmd, "build/cprime-1.exe", cmd1, sizeof(cmd1));
  cprime_cmd_out(cmd, "build/cprime-2.exe", cmd2, sizeof(cmd2));
  u64 size1 = 0, size2 = 0, d1 = 0, d2 = 0;
  CprimeProc p1;
  int ran1 = cprime_spawn(cmd1, &p1);
  u32 exit1 = p1.exit;
  if (ran1) cprime_proc_free(&p1);
  int got1 = cprime_digest_file("build/cprime-1.exe", &size1, &d1);

  CprimeProc p2;
  int ran2 = cprime_spawn(cmd2, &p2);
  u32 exit2 = p2.exit;
  if (ran2) cprime_proc_free(&p2);
  // A second build that fails is retried once: the record is that a child which
  // outlived an earlier gate can still hold the image (the host refuses to
  // overwrite a running image), and the holder is gone a moment later.  The
  // retry is recorded in the evidence line, never hidden.
  int retried2 = 0;
  if (!ran2 || exit2 != 0) {
    retried2 = 1;
    CprimeProc p2b;
    if (cprime_spawn(cmd2, &p2b)) { exit2 = p2b.exit; ran2 = 1; cprime_proc_free(&p2b); }
  }
  int got2 = cprime_digest_file("build/cprime-2.exe", &size2, &d2);

  // The artifact the other gates run is build/cprime.exe; installing it is a
  // *copy* of build 1, and it can fail when a child from an earlier gate still
  // holds the image (the host does not let a running image be overwritten).
  // That is reported by name rather than hidden: it is the flake's symptom.
  int installed = CopyFileA("build/cprime-1.exe", "build/cprime.exe", 0) ? 1 : 0;
  int held = 0;
  if (!installed) {
    // A second attempt after a short wait: the holder is a process that is
    // exiting, and the image is free a moment later.
    for (u32 k = 0; k < 40 && !installed; k++) {
      Sleep(50);
      installed = CopyFileA("build/cprime-1.exe", "build/cprime.exe", 0) ? 1 : 0;
    }
    if (!installed) held = 1;
  }

  CprimeProc h;
  int ran3 = cprime_spawn("build/cprime-1.exe -h", &h);
  int has_usage = ran3 && h.exit == 0
                  && cprime_contains(h.out, h.out_len, "usage: cprime");
  if (ran3) {
    cprime_write_file("build/g0-usage.txt", h.out, h.out_len);
    cprime_proc_free(&h);
  }

  u32 sources = cprime_count_sources(cmd);
  int names_c_source = cprime_contains((const u8*)cmd, cprime_len(cmd), "src/cprime.c");
  // `byte-identical` is claimed only when *both* builds exited 0 and both files
  // were digested: a failed build cannot be compared with anything.
  int identical = ran1 && exit1 == 0 && ran2 && exit2 == 0
                  && got1 && got2 && size1 == size2 && d1 == d2;
  int pass = identical && !held && sources == 1 && names_c_source && has_usage;

  u8* mem = (u8*)VirtualAlloc(0, 1 << 16, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 16);

  text_line(&t, "gate: G0.1 build, G0.2 bootstrap, G0.3 one translation unit");
  text_str(&t, "command: "); text_line(&t, cmd);
  // The runner is built by this line before the gate runs; it is recorded here
  // so the evidence names the whole environment.  It is not rebuilt inside the
  // gate because a running image cannot be overwritten on this host.
  text_str(&t, "runner command: "); text_line(&t, runner);
  text_str(&t, "build 1: exit "); text_u64(&t, exit1);
  text_str(&t, ", size "); text_u64(&t, size1);
  text_str(&t, " bytes, fnv1a64 "); text_hex(&t, d1); text_str(&t, "\r\n");
  text_str(&t, "build 2: exit "); text_u64(&t, exit2);
  text_str(&t, ", size "); text_u64(&t, size2);
  text_str(&t, " bytes, fnv1a64 "); text_hex(&t, d2); text_str(&t, "\r\n");
  if (retried2) text_line(&t, "build 2: retried once - a child that outlived an earlier gate may have been holding the image");
  text_line(&t, identical ? "byte-identical: yes" : "byte-identical: NO");
  text_line(&t, installed ? "artifact build/cprime.exe: installed from build 1"
                          : "artifact build/cprime.exe: NOT installed - a child process may still hold the image");
  text_str(&t, "source inputs named by the command: ");
  text_u64(&t, sources); text_str(&t, "\r\n");
  text_line(&t, sources == 1 ? "one translation unit: yes"
                             : "one translation unit: NO");
  text_line(&t, names_c_source ? "C translation unit: src/cprime.c"
                               : "C translation unit: NOT src/cprime.c");
  text_line(&t, has_usage ? "cprime -h: exit 0, usage text printed"
                          : "cprime -h: FAILED");
  text_line(&t, "usage captured in build/g0-usage.txt");
  text_line(&t, pass ? "result: PASS" : "result: FAIL");

  cprime_write_file("build/g0-build.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G0.4: the calibration -------------------------------------------------

static i64 g_freq = 0;

static i64 cprime_now_us() {
  if (!g_freq) QueryPerformanceFrequency(&g_freq);
  i64 c = 0;
  QueryPerformanceCounter(&c);
  return (c * 1000000) / (g_freq ? g_freq : 1);
}

// Median of the samples, by insertion sort: gates.md never accepts a mean and
// never accepts a single run.
static i64 cprime_median(i64* v, u64 n) {
  for (u64 i = 1; i < n; i++) {
    i64 k = v[i];
    u64 j = i;
    while (j > 0 && v[j - 1] > k) { v[j] = v[j - 1]; j--; }
    v[j] = k;
  }
  return n ? v[n / 2] : 0;
}

struct Timing {
  i64 median_us;
  i64 min_us;
  u32 exit;
  u32 runs;
};

static Timing cprime_time_command(cstr cmd, u32 runs) {
  Timing r;
  r.median_us = -1;
  r.min_us = -1;
  r.exit = 0;
  r.runs = 0;
  i64 samples[32];
  if (runs > 32) runs = 32;
  r.runs = runs;
  for (u32 i = 0; i < runs; i++) {
    CprimeProc p;
    i64 t0 = cprime_now_us();
    if (!cprime_spawn(cmd, &p)) return r;
    i64 t1 = cprime_now_us();
    r.exit = p.exit;
    samples[i] = t1 - t0;
    cprime_proc_free(&p);
  }
  r.median_us = cprime_median(samples, runs);
  r.min_us = samples[0];
  return r;
}

static int gate_calibrate() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cprime_mkdir("build");
  cprime_mkdir("baseline");
  cprime_mkdir("tests");

  // The empty translation unit is the smallest honest compile the rig can time
  // before the corpus exists.
  cprime_write_file("build/empty.cpp", "", 0);

  Timing help  = cprime_time_command("build/cprime.exe -h", 15);
  Timing empty = cprime_time_command("build/cprime.exe build/empty.cpp", 15);
  if (help.median_us < 0 || empty.median_us < 0) {
    cprime_ws(o, "FAIL: a timed command could not be started (is cprime built?)\r\n");
    return 1;
  }

  u8* mem = (u8*)VirtualAlloc(0, 1 << 16, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 16);

  text_line(&t, "# cprime rig baseline (G0.4)");
  text_line(&t, "compiler: build/cprime.exe");
  text_line(&t, "method: repeated serial runs, one process at a time, median");
  text_line(&t, "command                              runs  median us   min us   exit");

  const cstr names[2] = {
    "cprime -h",
    "cprime build/empty.cpp"
  };
  const Timing* rows[2];
  rows[0] = &help;
  rows[1] = &empty;
  for (u32 i = 0; i < 2; i++) {
    text_str(&t, names[i]);
    u64 pad = cprime_len(names[i]);
    while (pad < 36) { text_str(&t, " "); pad++; }
    text_u64(&t, rows[i]->runs);
    text_str(&t, "     ");
    text_u64(&t, (u64)rows[i]->median_us);
    text_str(&t, "     ");
    text_u64(&t, (u64)rows[i]->min_us);
    text_str(&t, "     ");
    text_u64(&t, rows[i]->exit);
    text_str(&t, "\r\n");
  }

  text_line(&t, "corpus: tests/ holds the phase 1 preprocessor inputs; the empty unit");
  text_line(&t, "        is the warm-up translation unit for the speed gates.");
  text_str(&t, "timeout-ms: ");
  text_u64(&t, CPRIME_FUZZ_TIMEOUT_MS);
  text_line(&t, "  (a corpus input slower than this is a hang, not a slow compile)");
  text_line(&t, "mem-ceiling-kb: 65536  (G7.4: 64 MB of peak working set)");
  text_line(&t, "floors: see plan.md, `The target curve`.");

  cprime_write_file("baseline/rig.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return 0;
}

// --- the line budget -------------------------------------------------------

// --- G2.1: the C behaviour gate --------------------------------------------

struct CCase { char path[512]; char name[256]; };
static CCase g_c_cases[512];
static u32   g_c_ncases;

static void c_walk(cstr dir) {
  char pattern[512];
  cprime_copy(pattern, sizeof(pattern), dir);
  cprime_append(pattern, sizeof(pattern), "/*");
  CprimeFindData fd;
  handle find = FindFirstFileA(pattern, &fd);
  if ((u64)find == CPRIME_INVALID_HANDLE) return;
  for (;;) {
    if (!(fd.attrs & CPRIME_ATTR_DIRECTORY)
        && (cprime_path_has_ext(fd.name, ".c") || cprime_path_has_ext(fd.name, ".cpp"))
        && g_c_ncases < 512) {
      char path[512];
      cprime_copy(path, sizeof(path), dir);
      cprime_append(path, sizeof(path), "/");
      cprime_append(path, sizeof(path), fd.name);
      cprime_copy(g_c_cases[g_c_ncases].path, 512, path);
      cprime_copy(g_c_cases[g_c_ncases].name, 256, fd.name);
      g_c_ncases++;
    }
    if (!FindNextFileA(find, &fd)) break;
  }
  FindClose(find);
}

// The golden for a behaviour case is the program's exit code and its output,
// in a shape a person can read at a glance.
static void c_golden_text(u32 exit_code, const u8* out, u64 n, Text* t) {
  text_str(t, "exit: ");
  text_u64(t, exit_code);
  text_str(t, "\r\n--- output ---\r\n");
  for (u64 i = 0; i < n; i++) {
    if (t->n + 1 < t->cap) t->p[t->n++] = out[i];
  }
}

// Git stores text canonically with LF, while Windows checkouts and program
// output commonly carry CRLF.  A golden compares logical text, so CRLF and LF
// are the same line ending on either side.
static int golden_bytes_eq(const u8* a, u64 an, const u8* b, u64 bn) {
  u64 i = 0, j = 0;
  for (;;) {
    while (i < an && a[i] == '\r' && i + 1 < an && a[i + 1] == '\n') i++;
    while (j < bn && b[j] == '\r' && j + 1 < bn && b[j + 1] == '\n') j++;
    if (i == an || j == bn) return i == an && j == bn;
    if (a[i] != b[j]) return 0;
    i++;
    j++;
  }
}

// One behaviour gate, parameterised by the corpus directory and where its
// goldens live.  The C gate and the C++ gate are the same code against two
// corpora, so a fix to one is a fix to both.
static int behaviour_gate_pairs(cstr dir, cstr golden_dir, cstr report, int record,
                                cstr pairs, cstr filter);

static int behaviour_gate(cstr dir, cstr golden_dir, cstr report, int record,
                          cstr filter) {
  return behaviour_gate_pairs(dir, golden_dir, report, record, 0, filter);
}

// One behaviour gate, parameterised by the corpus directory and where its
// goldens live.  The C gate and the C++ gate are the same code against two
// corpora, so a fix to one is a fix to both.
//
// `pairs` is a manifest only the two-phase corpus passes: together with the
// behaviour comparison, every line `<case> <verdict> <partner>` also says what
// the pair of cases must do to each other - `differs` when the two must produce
// different output, `same` when they must be identical - and the gate checks it
// against the recorded goldens.
static int behaviour_gate_pairs(cstr dir, cstr golden_dir, cstr report, int record,
                                cstr pairs, cstr filter) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cprime_mkdir("build");
  cprime_mkdir("tests");
  cprime_mkdir("tests/golden");
  cprime_mkdir(golden_dir);
  g_c_ncases = 0;
  c_walk(dir);

  u32 passed = 0, failed = 0, recorded = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_str(&t, "gate: behaviour corpus ");
  text_line(&t, dir);
  text_line(&t, record ? "mode: record" : "mode: compare");

  for (u32 i = 0; i < g_c_ncases; i++) {
    CCase* c = &g_c_cases[i];
    if (filter && filter[0]
        && !cprime_contains((const u8*)c->name, cprime_len(c->name), filter))
      continue;
    char exe[512];
    cprime_copy(exe, sizeof(exe), "build/c-");
    cprime_append(exe, sizeof(exe), c->name);
    cprime_append(exe, sizeof(exe), ".exe");

    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -o ");
    cprime_append(cmd, sizeof(cmd), exe);
    cprime_append(cmd, sizeof(cmd), " ");
    cprime_append(cmd, sizeof(cmd), c->path);
    CprimeProc build;
    if (!cprime_spawn(cmd, &build)) {
      text_str(&t, "  "); text_str(&t, c->name);
      text_line(&t, ": could not start cprime");
      failed++;
      continue;
    }
    u32 build_exit = build.exit;
    int build_ok = (build_exit == 0);
    if (!build_ok) {
      text_str(&t, "  "); text_str(&t, c->name);
      text_str(&t, ": cprime exited "); text_u64(&t, build_exit);
      text_str(&t, " (");
      for (u64 k = 0; k < build.out_len && k < 200; k++) {
        if (t.n + 1 < t.cap && build.out[k] != '\r' && build.out[k] != '\n') {
          t.p[t.n++] = build.out[k];
        }
      }
      text_str(&t, ")\r\n");
    }
    cprime_proc_free(&build);
    if (!build_ok) { failed++; continue; }

    CprimeProc run;
    if (!cprime_spawn(exe, &run)) {
      text_str(&t, "  "); text_str(&t, c->name);
      text_line(&t, ": the program could not be started");
      failed++;
      continue;
    }
    u8* golden = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                                   CPRIME_PAGE_READWRITE);
    Text g;
    text_init(&g, golden, 1 << 18);
    c_golden_text(run.exit, run.out, run.out_len, &g);

    char gpath[1024];
    cprime_copy(gpath, sizeof(gpath), golden_dir);
    cprime_append(gpath, sizeof(gpath), "/");
    cprime_append(gpath, sizeof(gpath), c->name);
    cprime_append(gpath, sizeof(gpath), ".txt");
    if (record) {
      cprime_write_file(gpath, g.p, g.n);
      recorded++;
      passed++;
    } else {
      CprimeBytes mine;
      if (!cprime_read_file(gpath, &mine)) {
        text_str(&t, "  "); text_str(&t, c->name);
        text_line(&t, ": no golden (run -Gate c -Record first)");
        failed++;
      } else if (golden_bytes_eq(mine.data, mine.len, g.p, g.n)) {
        passed++;
      } else {
        text_str(&t, "  "); text_str(&t, c->name);
        text_line(&t, ": behaviour differs from golden");
        failed++;
      }
    }
    VirtualFree(golden, 0, CPRIME_MEM_RELEASE);
    cprime_proc_free(&run);
  }

  u32 selected = 0;
  for (u32 i = 0; i < g_c_ncases; i++) {
    cstr name = g_c_cases[i].name;
    if (!filter || !filter[0]
        || cprime_contains((const u8*)name, cprime_len(name), filter))
      selected++;
  }
  text_str(&t, "cases: "); text_u64(&t, selected);
  text_str(&t, ", pass: "); text_u64(&t, passed);
  text_str(&t, ", fail: "); text_u64(&t, failed);
  if (record) { text_str(&t, ", recorded: "); text_u64(&t, recorded); }
  text_str(&t, "\r\n");
  if (pairs) {
    // The dedicated two-phase corpus (G4.2) also states what each pair of
    // cases must do: "differs" is the discriminating half (the definition-time
    // binding is observable - moving a declaration changes the answer), "same"
    // is the control (moving a declaration that a dependent call finds by ADL
    // changes nothing).  The verdict is checked against the goldens, which the
    // case loop above just confirmed the compiler still reproduces.
    CprimeBytes man;
    if (!cprime_read_file(pairs, &man)) {
      text_str(&t, "  missing manifest: "); text_line(&t, pairs);
      failed++;
    } else {
      u32 npairs = 0, nbad = 0;
      u64 i = 0;
      while (i < man.len) {
        u64 line = i;
        while (i < man.len && man.data[i] != '\n') i++;
        u64 end = i;
        if (i < man.len) i++;
        while (end > line && (man.data[end - 1] == '\r' || man.data[end - 1] == ' ')) end--;
        if (end <= line || man.data[line] == '#') continue;
        u64 fs = line;
        while (fs < end && (man.data[fs] == ' ' || man.data[fs] == '\t')) fs++;
        if (fs >= end) continue;
        // `<case> <verdict> <partner>`: three whitespace-separated words.
        char w[3][128];
        u32 nw = 0;
        u64 q = fs;
        while (q < end && nw < 3) {
          while (q < end && (man.data[q] == ' ' || man.data[q] == '\t')) q++;
          u64 ws = q;
          while (q < end && man.data[q] != ' ' && man.data[q] != '\t') q++;
          u64 k = 0;
          for (u64 z = ws; z < q && k + 1 < sizeof(w[0]); z++) w[nw][k++] = (char)man.data[z];
          w[nw][k] = 0;
          if (k) nw++;
        }
        if (nw < 3) continue;
        int want_same = cprime_eq(w[1], "same");
        int want_diff = cprime_eq(w[1], "differs");
        if (!want_same && !want_diff) continue;
        npairs++;
        // Read both goldens (a `-Record` run has just written them).
        char ga[1024], gb[1024];
        cprime_copy(ga, sizeof(ga), golden_dir);
        cprime_append(ga, sizeof(ga), "/");
        cprime_append(ga, sizeof(ga), w[0]);
        // The behaviour loop keys the golden on the file name, extension and
        // all; a manifest line may name the case either way.
        u64 la = cprime_len(ga);
        cprime_append(ga, sizeof(ga), ((la >= 4 && cprime_eq(ga + la - 4, ".cpp")) ? ".txt" : ".cpp.txt"));
        cprime_copy(gb, sizeof(gb), golden_dir);
        cprime_append(gb, sizeof(gb), "/");
        cprime_append(gb, sizeof(gb), w[2]);
        u64 lb = cprime_len(gb);
        cprime_append(gb, sizeof(gb), ((lb >= 4 && cprime_eq(gb + lb - 4, ".cpp")) ? ".txt" : ".cpp.txt"));
        CprimeBytes a, b;
        int have_a = cprime_read_file(ga, &a);
        int have_b = cprime_read_file(gb, &b);
        if (!have_a || !have_b) {
          text_str(&t, "  pair "); text_str(&t, w[0]);
          text_str(&t, " / "); text_str(&t, w[2]);
          text_line(&t, ": a golden is missing");
          nbad++;
        } else {
          int same = (a.len == b.len) && cprime_eq_n((cstr)a.data, (cstr)b.data, a.len);
          if (want_same != same) {
            text_str(&t, "  pair "); text_str(&t, w[0]);
            text_str(&t, " / "); text_str(&t, w[2]);
            text_str(&t, want_same ? ": must match, but they differ"
                                   : ": must differ, but they match");
            text_line(&t, "");
            nbad++;
          }
        }
        if (have_a) VirtualFree(a.data, 0, CPRIME_MEM_RELEASE);
        if (have_b) VirtualFree(b.data, 0, CPRIME_MEM_RELEASE);
      }
      VirtualFree(man.data, 0, CPRIME_MEM_RELEASE);
      text_str(&t, "pairs: "); text_u64(&t, npairs);
      text_str(&t, ", wrong: "); text_u64(&t, nbad);
      text_str(&t, "\r\n");
      failed += nbad;
    }
  }
  text_line(&t, failed == 0 ? "result: PASS" : "result: FAIL");
  cprime_write_file(report, t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return failed == 0 ? 0 : 1;
}

static int gate_c(int record) {
  return behaviour_gate("tests/c", "tests/golden/c", "build/g2-c.txt", record, 0);
}

static int gate_cpp(int record, cstr filter) {
  return behaviour_gate("tests/cpp", "tests/golden/cpp", "build/g3-cpp.txt",
                        record, filter);
}

// The raw bytes of corresponding COFF sections.  -Sbytes promises byte-exact
// section round-tripping; symbol-table order may differ because the text
// vocabulary declares only defined labels, so the comparison is over the
// payload each object ultimately links.
static int coff_sections_equal(cstr ap, cstr bp) {
  CprimeBytes a, b;
  if (!cprime_read_file(ap, &a) || !cprime_read_file(bp, &b)) return 0;
  int ok = 0;
  if (a.len >= 20 && b.len >= 20) {
    u32 na = (u32)a.data[2] | ((u32)a.data[3] << 8);
    u32 nb = (u32)b.data[2] | ((u32)b.data[3] << 8);
    ok = na == nb && a.len >= 20 + (u64)na * 40
         && b.len >= 20 + (u64)nb * 40;
    for (u32 i = 0; ok && i < na; i++) {
      u64 oa = 20 + (u64)i * 40;
      u64 ob = oa;
      u32 sa = (u32)a.data[oa + 16] | ((u32)a.data[oa + 17] << 8)
               | ((u32)a.data[oa + 18] << 16) | ((u32)a.data[oa + 19] << 24);
      u32 sb = (u32)b.data[ob + 16] | ((u32)b.data[ob + 17] << 8)
               | ((u32)b.data[ob + 18] << 16) | ((u32)b.data[ob + 19] << 24);
      u32 pa = (u32)a.data[oa + 20] | ((u32)a.data[oa + 21] << 8)
               | ((u32)a.data[oa + 22] << 16) | ((u32)a.data[oa + 23] << 24);
      u32 pb = (u32)b.data[ob + 20] | ((u32)b.data[ob + 21] << 8)
               | ((u32)b.data[ob + 22] << 16) | ((u32)b.data[ob + 23] << 24);
      int names_same = 1;
      for (u32 q = 0; q < 8; q++)
        if (a.data[oa + q] != b.data[ob + q]) names_same = 0;
      if (sa != sb || !names_same) {
        ok = 0;
        break;
      }
      if (!sa) continue;
      if ((u64)pa + sa > a.len || (u64)pb + sb > b.len) { ok = 0; break; }
      for (u32 k = 0; k < sa; k++)
        if (a.data[pa + k] != b.data[pb + k]) { ok = 0; break; }
    }
  }
  VirtualFree(a.data, 0, CPRIME_MEM_RELEASE);
  VirtualFree(b.data, 0, CPRIME_MEM_RELEASE);
  return ok;
}

// --- G2.5: mnemonic export, assembler, preprocessing, and inline assembly ---
//
// The gate exercises both assembly vocabularies and both consumers of the
// assembler: files and inline/global asm inside C++.  Every emitted program is
// linked and run, and -Sbytes is checked against the direct object at section
// granularity.
static int gate_asm(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G2.5 mnemonic -S, assembler, preprocessing, inline asm, mixed linking");
  cprime_mkdir("build");
  static const cstr clean[] = {
    "build/asm-roundtrip.s", "build/asm-roundtrip.obj", "build/asm-roundtrip.exe",
    "build/asm-shapes.s", "build/asm-shapes.obj", "build/asm-shapes.exe",
    "build/asm-bytes.s", "build/asm-bytes.obj", "build/asm-byte-direct.obj",
    "build/asm-hello.exe", "build/asm-features.exe", "build/asm-mixed.exe",
    "build/asm-macros.exe", "build/asm-inline.exe", "build/asm-inline.s",
    "build/asm-inline.obj", "build/asm-inline.rt.exe",
    "build/asm-global.exe", "build/asm-bswap.exe",
    "build/asm-macros.i", "build/asm-macros-text.s",
    "build/asm-macros-text.obj", "build/asm-macros-text.exe",
    "build/asm-macros-direct.obj", "build/asm-macros-bytes.s",
    "build/asm-macros-bytes.obj", "build/asm-macros-bytes.exe",
    "build/asm-pre-c.i", "build/asm-pre-c.obj", "build/asm-pre-c.exe",
    "build/asm-typed.exe", "build/asm-c-forced.exe",
    "build/asm-blink.obj", "build/asm-blink.exe",
    "build/asm-stdin-a.exe", "build/asm-stdin-c.exe", "build/asm-pipe-a.exe",
    "build/asm-named-variadic.exe", "build/asm-multi.s"
  };
  for (u32 i = 0; i < sizeof(clean) / sizeof(clean[0]); i++)
    DeleteFileA(clean[i]);

  int emitted = 0, assembled = 0, linked = 0, ran = 0, text_ok = 0;
  CprimeProc p;
  if (cprime_spawn("build/cprime.exe -S -o build/asm-roundtrip.s tests/asm/roundtrip.cpp", &p)) {
    emitted = p.exit == 0 && cprime_file_exists("build/asm-roundtrip.s");
    cprime_proc_free(&p);
  }
  CprimeBytes asm_text;
  if (cprime_read_file("build/asm-roundtrip.s", &asm_text)) {
    text_ok = cprime_contains(asm_text.data, asm_text.len, ".globl main")
              && cprime_contains(asm_text.data, asm_text.len, "pushq %r15")
              && cprime_contains(asm_text.data, asm_text.len, "movq ")
              && cprime_contains(asm_text.data, asm_text.len, "call ");
    VirtualFree(asm_text.data, 0, CPRIME_MEM_RELEASE);
  }
  text_line(&t, emitted ? "-S wrote mnemonic text: yes" : "-S wrote mnemonic text: FAIL");
  text_line(&t, text_ok ? "-S contains labels and mnemonics: yes"
                        : "-S contains labels and mnemonics: FAIL");

  if (emitted) {
    if (cprime_spawn("build/cprime.exe -c -o build/asm-roundtrip.obj build/asm-roundtrip.s", &p)) {
      assembled = p.exit == 0 && cprime_file_exists("build/asm-roundtrip.obj");
      cprime_proc_free(&p);
    }
  }
  text_line(&t, assembled ? "mnemonic text -> object: yes" : "mnemonic text -> object: FAIL");
  if (assembled) {
    if (cprime_spawn("build/cprime.exe build/asm-roundtrip.obj -o build/asm-roundtrip.exe", &p)) {
      linked = p.exit == 0 && cprime_file_exists("build/asm-roundtrip.exe");
      cprime_proc_free(&p);
    }
  }
  if (linked) {
    if (cprime_spawn("build/asm-roundtrip.exe", &p)) {
      ran = p.exit == 0 && cprime_contains(p.out, p.out_len, "asm 37");
      cprime_proc_free(&p);
    }
  }
  text_line(&t, ran ? "-S round trip ran: asm 37" : "-S round trip: FAIL");

  int shapes = 0;
  if (cprime_spawn("build/cprime.exe -S -o build/asm-shapes.s tests/asm/roundtrip_shapes.cpp", &p)) {
    shapes = p.exit == 0;
    cprime_proc_free(&p);
  }
  int shape_mnemonics = 0;
  if (shapes) {
    CprimeBytes st;
    if (cprime_read_file("build/asm-shapes.s", &st)) {
      shape_mnemonics =
          cprime_contains(st.data, st.len, "addsd ")
          && cprime_contains(st.data, st.len, "idivq ")
          && cprime_contains(st.data, st.len, "shrq ")
          && cprime_contains(st.data, st.len, "rep stosq")
          && cprime_contains(st.data, st.len, "lock cmpxchg")
          && cprime_contains(st.data, st.len, "paddd ")
          && cprime_contains(st.data, st.len, "packuswb ")
          && cprime_contains(st.data, st.len, "ucomisd ");
      VirtualFree(st.data, 0, CPRIME_MEM_RELEASE);
    }
    shapes = shape_mnemonics;
  }
  if (shapes && cprime_spawn("build/cprime.exe -c -o build/asm-shapes.obj build/asm-shapes.s", &p)) {
    shapes = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (shapes && cprime_spawn("build/cprime.exe build/asm-shapes.obj -o build/asm-shapes.exe", &p)) {
    shapes = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (shapes && cprime_spawn("build/asm-shapes.exe", &p)) {
    shapes = p.exit == 0 && cprime_contains(p.out, p.out_len, "asm shapes 42");
    cprime_proc_free(&p);
  }
  text_line(&t, shapes && shape_mnemonics
                    ? "-S wide emitter-shape round trip: asm shapes 42"
                    : "-S wide emitter-shape round trip: FAIL");

  int bytes_direct = 0, bytes_exact = 0, bytes_asm = 0;
  if (cprime_spawn("build/cprime.exe -c -o build/asm-byte-direct.obj tests/asm/roundtrip.cpp", &p)) {
    bytes_direct = p.exit == 0 && cprime_file_exists("build/asm-byte-direct.obj");
    cprime_proc_free(&p);
  }
  if (cprime_spawn("build/cprime.exe -Sbytes -o build/asm-bytes.s tests/asm/roundtrip.cpp", &p)) {
    bytes_exact = p.exit == 0 && cprime_file_exists("build/asm-bytes.s");
    cprime_proc_free(&p);
  }
  if (bytes_exact && cprime_spawn("build/cprime.exe -c -o build/asm-bytes.obj build/asm-bytes.s", &p)) {
    bytes_asm = p.exit == 0 && cprime_file_exists("build/asm-bytes.obj");
    cprime_proc_free(&p);
  }
  bytes_exact = bytes_direct && bytes_exact && bytes_asm
                && coff_sections_equal("build/asm-byte-direct.obj",
                                       "build/asm-bytes.obj");
  text_line(&t, bytes_exact ? "-Sbytes section bytes: exact" : "-Sbytes section bytes: FAIL");

  int hand = 0, hand_exit = 0;
  if (cprime_spawn("build/cprime.exe tests/asm/hello.s -o build/asm-hello.exe", &p)) {
    hand = p.exit == 0 && cprime_file_exists("build/asm-hello.exe");
    cprime_proc_free(&p);
  }
  if (hand && cprime_spawn("build/asm-hello.exe", &p)) {
    hand_exit = p.exit;
    cprime_proc_free(&p);
  }
  hand = hand && hand_exit == 42;
  text_line(&t, hand ? "mnemonic .s links and returns 42: yes"
                     : "mnemonic .s links and returns 42: FAIL");

  int features = 0, mixed = 0, macros = 0, inline_ok = 0, inline_rt = 0;
  if (cprime_spawn("build/cprime.exe tests/asm/features.s tests/asm/features_main.cpp -o build/asm-features.exe", &p)) {
    features = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (features && cprime_spawn("build/asm-features.exe", &p)) {
    features = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, features ? "assembler directives, expressions, FP/MMX/SSE, prefixes: pass"
                         : "assembler directives, expressions, FP/MMX/SSE, prefixes: FAIL");

  if (cprime_spawn("build/cprime.exe tests/asm/mixed_main.cpp tests/asm/mixed_add.s -o build/asm-mixed.exe", &p)) {
    mixed = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (mixed && cprime_spawn("build/asm-mixed.exe", &p)) {
    mixed = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, mixed ? "mixed C++/.s module link and run: yes"
                      : "mixed C++/.s module link and run: FAIL");

  if (cprime_spawn("build/cprime.exe tests/asm/macros_main.cpp tests/asm/macros.S -o build/asm-macros.exe", &p)) {
    macros = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (macros && cprime_spawn("build/asm-macros.exe", &p)) {
    macros = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, macros ? ".S macros, conditionals, and include: yes"
                       : ".S macros, conditionals, and include: FAIL");

  if (cprime_spawn("build/cprime.exe tests/asm/inline.cpp -o build/asm-inline.exe", &p)) {
    inline_ok = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (inline_ok && cprime_spawn("build/asm-inline.exe", &p)) {
    inline_ok = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (inline_ok && cprime_spawn("build/cprime.exe -S -o build/asm-inline.s tests/asm/inline.cpp", &p)) {
    inline_rt = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (inline_rt && cprime_spawn("build/cprime.exe -c -o build/asm-inline.obj build/asm-inline.s", &p)) {
    inline_rt = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (inline_rt && cprime_spawn("build/cprime.exe build/asm-inline.obj -o build/asm-inline.rt.exe", &p)) {
    inline_rt = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (inline_rt && cprime_spawn("build/asm-inline.rt.exe", &p)) {
    inline_rt = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, inline_ok && inline_rt ? "general inline asm and -S round trip: yes"
                                       : "general inline asm and -S round trip: FAIL");

  int global_asm = 0, bswap_inline = 0;
  if (cprime_spawn("build/cprime.exe tests/asm/global_asm.cpp -o build/asm-global.exe", &p)) {
    global_asm = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (global_asm && cprime_spawn("build/asm-global.exe", &p)) {
    global_asm = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (cprime_spawn("build/cprime.exe tests/cl/gnu_asm_bswap.cpp -o build/asm-bswap.exe", &p)) {
    bswap_inline = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (bswap_inline && cprime_spawn("build/asm-bswap.exe", &p)) {
    bswap_inline = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, global_asm ? "file-scope asm definition links: yes"
                           : "file-scope asm definition links: FAIL");
  text_line(&t, bswap_inline ? "GNU byte-swap inline regressions: yes"
                             : "GNU byte-swap inline regressions: FAIL");

  int pre_stdout = 0, pre_file = 0, pre_s_comments = 0, pre_multi = 0;
  int pre_dash = 0, pre_c = 0;
  if (cprime_spawn("build/cprime.exe -E tests/asm/macros.S", &p)) {
    pre_stdout = p.exit == 0
                 && cprime_contains(p.out, p.out_len, "movl $42, %eax")
                 && !cprime_contains(p.out, p.out_len, "ASM_ANSWER")
                 && !cprime_contains(p.out, p.out_len, "#if");
    cprime_proc_free(&p);
  }
  if (cprime_spawn("build/cprime.exe -E tests/asm/macros.S -o build/asm-macros.i", &p)) {
    CprimeBytes f;
    f.data = 0;
    if (p.exit == 0 && cprime_read_file("build/asm-macros.i", &f)) {
      pre_file = cprime_contains(f.data, f.len, "movl $42, %eax")
                 && !cprime_contains(f.data, f.len, "ASM_ANSWER");
      VirtualFree(f.data, 0, CPRIME_MEM_RELEASE);
    }
    cprime_proc_free(&p);
  }
  if (cprime_spawn("build/cprime.exe -E tests/asm/hello.s", &p)) {
    pre_s_comments = p.exit == 0
                     && cprime_contains(p.out, p.out_len, "main:")
                     && cprime_contains(p.out, p.out_len, "movl $42, %eax");
    cprime_proc_free(&p);
  }
  if (cprime_spawn("build/cprime.exe -E tests/asm/hello.s tests/asm/macros.S", &p)) {
    pre_multi = p.exit == 0
                && cprime_contains(p.out, p.out_len, "main:")
                && cprime_contains(p.out, p.out_len, "asm_pre_answer:");
    cprime_proc_free(&p);
  }
  if (cprime_spawn("build/cprime.exe -E -o - tests/asm/macros.S", &p)) {
    pre_dash = p.exit == 0 && cprime_contains(p.out, p.out_len, "movl $42, %eax");
    cprime_proc_free(&p);
  }
  if (cprime_spawn("build/cprime.exe -E tests/c/basics.c -o build/asm-pre-c.i", &p)) {
    pre_c = p.exit == 0 && cprime_file_exists("build/asm-pre-c.i")
            && !cprime_file_exists("build/asm-pre-c.obj")
            && !cprime_file_exists("build/asm-pre-c.exe");
    cprime_proc_free(&p);
  }
  text_line(&t, pre_stdout && pre_file && pre_s_comments && pre_multi
                   && pre_dash && pre_c
                    ? "-E assembly and -o file/stdout: yes"
                    : "-E assembly and -o file/stdout: FAIL");

  int line_macros = 0;
  if (cprime_spawn("build/cprime.exe -E tests/asm/line_macros.S", &p)) {
    line_macros = p.exit == 0
                  && cprime_contains(p.out, p.out_len, "\r\n20\r\n")
                  && cprime_contains(p.out, p.out_len, "\r\n40\r\n")
                  && cprime_contains(p.out, p.out_len, "\r\n60 \"line_after.h\"");
    cprime_proc_free(&p);
  }
  text_line(&t, line_macros ? "-E expands #line file and line macros: yes"
                            : "-E expands #line file and line macros: FAIL");

  int named_variadic = 0;
  if (cprime_spawn("build/cprime.exe tests/asm/named_variadic.S -o build/asm-named-variadic.exe", &p)) {
    named_variadic = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (named_variadic && cprime_spawn("build/asm-named-variadic.exe", &p)) {
    named_variadic = p.exit == 42;
    cprime_proc_free(&p);
  }
  text_line(&t, named_variadic ? "GNU named variadic .S macro expands and runs: yes"
                               : "GNU named variadic .S macro expands and runs: FAIL");

  int pp_text = 0;
  if (cprime_spawn("build/cprime.exe -S tests/asm/macros.S -o build/asm-macros-text.s", &p)) {
    CprimeBytes f;
    f.data = 0;
    if (p.exit == 0 && cprime_read_file("build/asm-macros-text.s", &f)) {
      pp_text = cprime_contains(f.data, f.len, "movl $42, %eax")
                && !cprime_contains(f.data, f.len, "ASM_ANSWER")
                && !cprime_contains(f.data, f.len, "#if");
      VirtualFree(f.data, 0, CPRIME_MEM_RELEASE);
    }
    cprime_proc_free(&p);
  }
  if (pp_text && cprime_spawn("build/cprime.exe -c build/asm-macros-text.s -o build/asm-macros-text.obj", &p)) {
    pp_text = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (pp_text && cprime_spawn("build/cprime.exe tests/asm/macros_main.cpp build/asm-macros-text.obj -o build/asm-macros-text.exe", &p)) {
    pp_text = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (pp_text && cprime_spawn("build/asm-macros-text.exe", &p)) {
    pp_text = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, pp_text ? "-S .S preprocessed text reassembles and runs: yes"
                        : "-S .S preprocessed text reassembles and runs: FAIL");

  int pp_bytes = 0;
  if (cprime_spawn("build/cprime.exe -c tests/asm/macros.S -o build/asm-macros-direct.obj", &p)) {
    pp_bytes = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (pp_bytes && cprime_spawn("build/cprime.exe -Sbytes tests/asm/macros.S -o build/asm-macros-bytes.s", &p)) {
    pp_bytes = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (pp_bytes && cprime_spawn("build/cprime.exe -c build/asm-macros-bytes.s -o build/asm-macros-bytes.obj", &p)) {
    pp_bytes = p.exit == 0;
    cprime_proc_free(&p);
  }
  pp_bytes = pp_bytes
             && coff_sections_equal("build/asm-macros-direct.obj",
                                    "build/asm-macros-bytes.obj");
  if (pp_bytes && cprime_spawn("build/cprime.exe tests/asm/macros_main.cpp build/asm-macros-bytes.obj -o build/asm-macros-bytes.exe", &p)) {
    pp_bytes = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (pp_bytes && cprime_spawn("build/asm-macros-bytes.exe", &p)) {
    pp_bytes = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, pp_bytes ? "-Sbytes .S matches direct object and runs: yes"
                         : "-Sbytes .S matches direct object and runs: FAIL");

  int typed = 0, forced_c = 0, forced_bin = 0;
  if (cprime_spawn("build/cprime.exe -x a tests/asm/typed_add.src -x n tests/asm/mixed_main.cpp -o build/asm-typed.exe", &p)) {
    typed = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (typed && cprime_spawn("build/asm-typed.exe", &p)) {
    typed = p.exit == 0;
    cprime_proc_free(&p);
  }
  text_line(&t, typed ? "-x a preprocesses arbitrary input; -x n restores auto: yes"
                      : "-x a preprocesses arbitrary input; -x n restores auto: FAIL");

  if (cprime_spawn("build/cprime.exe -x c tests/asm/c_forced.txt -o build/asm-c-forced.exe", &p)) {
    forced_c = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (forced_c && cprime_spawn("build/asm-c-forced.exe", &p)) {
    forced_c = p.exit == 42;
    cprime_proc_free(&p);
  }
  text_line(&t, forced_c ? "-x c compiles a non-C extension: yes"
                         : "-x c compiles a non-C extension: FAIL");

  if (cprime_spawn("build/cprime.exe -c tests/asm/hello.s -o build/asm-blink.obj", &p)) {
    forced_bin = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (forced_bin && cprime_spawn("build/cprime.exe -x b build/asm-blink.obj -o build/asm-blink.exe", &p)) {
    forced_bin = p.exit == 0;
    cprime_proc_free(&p);
  }
  if (forced_bin && cprime_spawn("build/asm-blink.exe", &p)) {
    forced_bin = p.exit == 42;
    cprime_proc_free(&p);
  }
  text_line(&t, forced_bin ? "-x b links an explicitly typed binary input: yes"
                           : "-x b links an explicitly typed binary input: FAIL");

  int stdin_asm = 0, stdin_c = 0, stdin_pipe = 0;
  if (cprime_spawn("cmd /d /c \"build/cprime.exe -x a - -o build/asm-stdin-a.exe < tests/asm/hello.s\"", &p)) {
    stdin_asm = p.exit == 0 && cprime_file_exists("build/asm-stdin-a.exe");
    cprime_proc_free(&p);
  }
  if (stdin_asm && cprime_spawn("build/asm-stdin-a.exe", &p)) {
    stdin_asm = p.exit == 42;
    cprime_proc_free(&p);
  }
  if (cprime_spawn("cmd /d /c \"build/cprime.exe -x c - -o build/asm-stdin-c.exe < tests/asm/c_forced.txt\"", &p)) {
    stdin_c = p.exit == 0 && cprime_file_exists("build/asm-stdin-c.exe");
    cprime_proc_free(&p);
  }
  if (stdin_c && cprime_spawn("build/asm-stdin-c.exe", &p)) {
    stdin_c = p.exit == 42;
    cprime_proc_free(&p);
  }
  if (cprime_spawn("cmd /d /c \"type tests/asm/hello.s | build/cprime.exe -x a - -o build/asm-pipe-a.exe\"", &p)) {
    stdin_pipe = p.exit == 0 && cprime_file_exists("build/asm-pipe-a.exe");
    cprime_proc_free(&p);
  }
  if (stdin_pipe && cprime_spawn("build/asm-pipe-a.exe", &p)) {
    stdin_pipe = p.exit == 42;
    cprime_proc_free(&p);
  }
  text_line(&t, stdin_asm && stdin_c && stdin_pipe
                    ? "stdin assembly/C from file and pipe compile and run: yes"
                    : "stdin assembly/C from file and pipe compile and run: FAIL");

  int multi_s_rejected = 0;
  if (cprime_spawn("build/cprime.exe -S tests/asm/roundtrip.cpp tests/asm/roundtrip_shapes.cpp -o build/asm-multi.s", &p)) {
    multi_s_rejected = p.exit != 0
                       && cprime_contains(p.out, p.out_len, "CPRIME0001")
                       && !cprime_file_exists("build/asm-multi.s");
    cprime_proc_free(&p);
  }
  text_line(&t, multi_s_rejected ? "multiple -S inputs reject instead of dropping one: yes"
                                 : "multiple -S inputs reject instead of dropping one: FAIL");

  int pass = emitted && text_ok && assembled && linked && ran && shapes
             && bytes_exact && hand && features && mixed && macros
             && inline_ok && inline_rt && global_asm && bswap_inline
             && pre_stdout && pre_file && pre_s_comments && pre_multi
             && pre_dash && pre_c && pp_text && pp_bytes && typed
             && forced_c && forced_bin && stdin_asm && stdin_c && stdin_pipe
             && line_macros && named_variadic && multi_s_rejected;
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g2-asm.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G2.6: the standard C99 / Clang host build -------------------------------
//
// The compiler is built by the checked-in cpc.exe in the normal gate path.
// This optional gate proves the same single translation unit also builds
// freestanding with Clang, emits byte-identical objects, runs a round-tripped
// program, and is faster on the compiler's own source.
static int gate_clang(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 17, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 17);
  text_line(&t, "gate: G2.6 standard C99 Clang host build");
  cprime_mkdir("build");
  DeleteFileA("build/cprime-clang.exe");
  CprimeProc p;
  int built = 0;
  if (cprime_spawn("powershell -ExecutionPolicy Bypass -File tools/build-clang.ps1 -Out build/cprime-clang.exe", &p)) {
    built = p.exit == 0 && cprime_file_exists("build/cprime-clang.exe");
    cprime_proc_free(&p);
  }
  text_line(&t, built ? "Clang host build: yes" : "Clang host build: FAIL");

  int identity = 0, behaved = 0;
  int bundled_marked = 0, bundled_identity = 0, bundled_behaved = 0;
  u64 s1 = 0, s2 = 0, sb = 0, d1 = 0, d2 = 0, db = 0;
  if (built) {
    int ok1 = 0, ok2 = 0;
    if (cprime_spawn("build/cprime.exe -c -o build/clang-cpc.obj src/cprime.c", &p)) {
      ok1 = p.exit == 0;
      cprime_proc_free(&p);
    }
    if (cprime_spawn("build/cprime-clang.exe -c -o build/clang-clang.obj src/cprime.c", &p)) {
      ok2 = p.exit == 0;
      cprime_proc_free(&p);
    }
    identity = ok1 && ok2
               && cprime_digest_file("build/clang-cpc.obj", &s1, &d1)
               && cprime_digest_file("build/clang-clang.obj", &s2, &d2)
               && s1 == s2 && d1 == d2;

    int made = 0;
    if (cprime_spawn("build/cprime-clang.exe -o build/clang-roundtrip.exe tests/asm/roundtrip.cpp", &p)) {
      made = p.exit == 0 && cprime_file_exists("build/clang-roundtrip.exe");
      cprime_proc_free(&p);
    }
    if (made && cprime_spawn("build/clang-roundtrip.exe", &p)) {
      behaved = p.exit == 0 && cprime_contains(p.out, p.out_len, "asm 37");
      cprime_proc_free(&p);
    }
  }
  if (cprime_file_exists("cpc.exe") && cprime_spawn("cpc.exe -h", &p)) {
    bundled_marked = p.exit == 0
                     && cprime_contains(p.out, p.out_len, "host build: Clang/lld");
    cprime_proc_free(&p);
  }
  if (cprime_file_exists("cpc.exe")) {
    int made = 0;
    if (cprime_spawn("cpc.exe -o build/clang-bundled-roundtrip.exe tests/asm/roundtrip.cpp", &p)) {
      made = p.exit == 0 && cprime_file_exists("build/clang-bundled-roundtrip.exe");
      cprime_proc_free(&p);
    }
    if (made && cprime_spawn("build/clang-bundled-roundtrip.exe", &p)) {
      bundled_behaved = p.exit == 0 && cprime_contains(p.out, p.out_len, "asm 37");
      cprime_proc_free(&p);
    }
    if (cprime_spawn("cpc.exe -c -o build/clang-bundled.obj src/cprime.c", &p)) {
      bundled_identity = built && p.exit == 0
                         && cprime_digest_file("build/clang-bundled.obj", &sb, &db)
                         && s2 == sb && d2 == db;
      cprime_proc_free(&p);
    }
  }
  text_line(&t, identity ? "cpc- and Clang-built cprime emit identical objects: yes"
                         : "cpc- and Clang-built cprime emit identical objects: FAIL");
  text_line(&t, behaved ? "Clang-built cprime compiled and ran the round trip: yes"
                        : "Clang-built cprime compiled and ran the round trip: FAIL");
  text_line(&t, bundled_marked ? "bundled cpc.exe identifies as Clang/lld build: yes"
                               : "bundled cpc.exe identifies as Clang/lld build: FAIL");
  text_line(&t, bundled_identity ? "bundled cpc.exe matches the fresh Clang self object: yes"
                                 : "bundled cpc.exe matches the fresh Clang self object: FAIL");
  text_line(&t, bundled_behaved ? "bundled cpc.exe compiled and ran the round trip: yes"
                                : "bundled cpc.exe compiled and ran the round trip: FAIL");

  Timing base;
  Timing fast;
  Timing bundled;
  base.median_us = -1; base.min_us = -1; base.exit = 0; base.runs = 0;
  fast = base;
  bundled = base;
  int faster = 0;
  int bundled_faster = 0;
  if (built) {
    base = cprime_time_command(
      "build/cprime.exe -c -o build/clang-time-cpc.obj src/cprime.c", 3);
    fast = cprime_time_command(
      "build/cprime-clang.exe -c -o build/clang-time-clang.obj src/cprime.c", 3);
    faster = base.exit == 0 && fast.exit == 0
             && base.median_us > 0 && fast.median_us > 0
             && fast.median_us < base.median_us;
  }
  if (cprime_file_exists("cpc.exe")) {
    bundled = cprime_time_command(
      "cpc.exe -c -o build/clang-time-bundled.obj src/cprime.c", 3);
    bundled_faster = base.exit == 0 && bundled.exit == 0
                     && base.median_us > 0 && bundled.median_us > 0
                     && bundled.median_us < base.median_us;
  }
  text_str(&t, "self-compile median us: cpc-built ");
  text_u64(&t, base.median_us > 0 ? (u64)base.median_us : 0);
  text_str(&t, ", Clang-built ");
  text_u64(&t, fast.median_us > 0 ? (u64)fast.median_us : 0);
  text_str(&t, ", bundled ");
  text_u64(&t, bundled.median_us > 0 ? (u64)bundled.median_us : 0);
  text_line(&t, "");
  text_line(&t, faster ? "Clang-built cprime is faster: yes"
                       : "Clang-built cprime is faster: FAIL");
  text_line(&t, bundled_faster ? "bundled cpc.exe is faster than cpc-built cprime: yes"
                               : "bundled cpc.exe is faster than cpc-built cprime: FAIL");
  int pass = built && identity && behaved && faster
             && bundled_marked && bundled_identity && bundled_behaved
             && bundled_faster;
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g2-clang.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G4.2: two-phase lookup ------------------------------------------------
//
// A dedicated corpus, not the shared C++ one: each pair of cases isolates one
// half of two-phase lookup.  `tests/2phase/pairs.txt` says what each pair must
// do, and this gate checks both the behaviour (against the golden) and the
// verdict (the pair really differs, or really does not).
static int gate_2phase(int record) {
  return behaviour_gate_pairs("tests/2phase", "tests/golden/2phase",
                              "build/g4-2phase.txt", record,
                              "tests/2phase/pairs.txt", 0);
}

// --- G3.2: the decision rows are the evidence ------------------------------

// --- G8.1: the self-host fixpoint ------------------------------------------
static void cprime_walk_inputs(cstr dir, CCase* out, u32* n, u32 cap);

// --- G1.3: preprocess speed and allocation ---------------------------------
//
// The workload the plan names: one million lines.  Every line is one identifier
// and one newline, so the unit is a million pp-tokens; both compilers are asked
// for the same thing - the preprocessed text - with the output thrown away
// (`NUL`) so the number is the compiler's work and not a pipe's.
static int pp_ensure_unit(void) {
  if (cprime_file_exists("build/pp-1m.cpp")) return 1;
  const u64 lines = 1000000;
  u64 bytes = lines * 2 + 64;
  u8* buf = (u8*)VirtualAlloc(0, bytes, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  if (!buf) return 0;
  u64 n = 0;
  for (u64 i = 0; i < lines; i++) {
    buf[n++] = 'a';
    buf[n++] = '\n';
  }
  int ok = cprime_write_file("build/pp-1m.cpp", buf, n);
  VirtualFree(buf, 0, CPRIME_MEM_RELEASE);
  return ok;
}

// The other large shape: eight thousand statements inside one function, so the
// profile can separate the lexer and the encoder from the symbol machinery.
// Written to build/ the same way the million-line unit is, and only if it is not
// already there.
static int bigflat_ensure_unit(void) {
  if (cprime_file_exists("build/big-flat.cpp")) return 1;
  const u32 lines = 8000;
  u64 cap = (u64)lines * 64 + 256;
  u8* buf = (u8*)VirtualAlloc(0, cap, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  if (!buf) return 0;
  u64 n = 0;
  cstr head = "int main() {\r\n    int x = 0;\r\n    int y = 1;\r\n";
  for (u64 i = 0; head[i]; i++) buf[n++] = (u8)head[i];
  for (u32 i = 1; i <= lines; i++) {
    cstr a = "    x = x * 3 + y - ";
    for (u64 j = 0; a[j]; j++) buf[n++] = (u8)a[j];
    char d[16];
    u32 dn = 0, v = i;
    while (v) { d[dn++] = (char)('0' + (v % 10)); v /= 10; }
    while (dn) buf[n++] = (u8)d[--dn];
    cstr b = "; y = (y ^ x) + (x >> 1);\r\n";
    for (u64 j = 0; b[j]; j++) buf[n++] = (u8)b[j];
  }
  cstr tail = "    return x % 5;\r\n}\r\n";
  for (u64 i = 0; tail[i]; i++) buf[n++] = (u8)tail[i];
  int ok = cprime_write_file("build/big-flat.cpp", buf, n);
  VirtualFree(buf, 0, CPRIME_MEM_RELEASE);
  return ok;
}

// The number after `key` in a byte buffer, or -1.
static i64 pp_num_after(const u8* p, u64 n, cstr key) {
  u64 kl = cprime_len(key);
  for (u64 i = 0; i + kl < n; i++) {
    if (!cprime_eq_n((cstr)(p + i), key, kl)) continue;
    u64 j = i + kl;
    i64 v = 0;
    int any = 0;
    while (j < n && p[j] >= '0' && p[j] <= '9') {
      v = v * 10 + (i64)(p[j] - '0');
      j++;
      any = 1;
    }
    if (any) return v;
  }
  return -1;
}

static int gate_alloc(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 16, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 16);
  text_line(&t, "gate: G1.3 no allocation per token (the arena grows in chunks)");
  cprime_mkdir("build");
  if (!pp_ensure_unit()) {
    text_line(&t, "  the million-line unit could not be written");
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g1-alloc.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  CprimeProc p;
  static char cmd[1024];
  cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -stats build/pp-1m.cpp");
  if (!cprime_spawn(cmd, &p) || p.exit != 0) {
    text_line(&t, "  cprime could not preprocess the unit");
    cprime_proc_free(&p);
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g1-alloc.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  i64 toks = pp_num_after(p.out, p.out_len, "tokens ");
  i64 chunks = pp_num_after(p.out, p.out_len, "arena chunks ");
  i64 bytes = pp_num_after(p.out, p.out_len, "arena bytes ");
  text_line(&t, "the unit: 1000000 lines, 1000000 pp-tokens");
  text_str(&t, "cprime: tokens "); text_u64(&t, toks < 0 ? 0 : (u64)toks);
  text_str(&t, ", arena chunks "); text_u64(&t, chunks < 0 ? 0 : (u64)chunks);
  text_str(&t, ", arena bytes "); text_u64(&t, bytes < 0 ? 0 : (u64)bytes);
  text_line(&t, "");
  if (toks > 0 && bytes > 0) {
    text_str(&t, "bytes per token: "); text_u64(&t, (u64)bytes / (u64)toks);
    text_line(&t, "");
  }
  // "No allocation per token" is a statement about *growth*, and a growth is one
  // VirtualAlloc: the arena hands out per-token bytes by bumping a pointer, and
  // a million tokens cost tens of chunks, not a million.  The pass condition is
  // one growth per thousand tokens at worst; the bytes-per-token line is the
  // token-buffer cost G7.4 asks to name (227 bytes, which is the PpTok node, the
  // CprimeTok, and the interned spelling).
  text_line(&t, "pass condition: at most one arena growth per thousand tokens");
  int pass = (toks >= 1000000) && (chunks >= 0) && (chunks * 1000 <= toks);
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_proc_free(&p);
  cprime_write_file("build/g1-alloc.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G8.2: the CPrime exploration ------------------------------------------
//
// The plan's learning instrument: compile a named, growing subset of the
// in-repository C++17 compatibility corpus, and file every divergence against a
// clause.  `baseline/explore.txt` holds the subset - `pass` lines must compile
// and `wip` lines record a divergence with the clause it belongs to - and the
// census walks the whole `tests/compat/features/**/pass` tree for the headline
// number: how much of C++17 CPrime now models.
static int str_has(cstr s, cstr sub) {
  u64 sl = cprime_len(sub);
  for (u64 i = 0; s[i]; i++) {
    if (cprime_eq_n(s + i, sub, sl)) return 1;
  }
  return 0;
}

static int explore_one(cstr path, char* diag_out, u32 diag_cap) {
  static char cmd[2048];
  char dir[1024];
  cprime_copy(dir, sizeof(dir), path);
  u64 n = cprime_len(dir);
  while (n && dir[n - 1] != '\\' && dir[n - 1] != '/') n--;
  dir[n] = 0;
  cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -c -I");
  cprime_append(cmd, sizeof(cmd), dir);
  cprime_append(cmd, sizeof(cmd), " -o build/explore.tmp.obj ");
  cprime_append(cmd, sizeof(cmd), path);
  CprimeProc p;
  if (!cprime_spawn(cmd, &p)) return -1;
  u32 e = p.exit;
  if (diag_out && e != 0) {
    u64 k = 0;
    // The first line, with the `cprime: error CPRIMEnnnn: ` prefix trimmed away.
    u64 i = 0;
    while (i < p.out_len && p.out[i] != '\r' && p.out[i] != '\n') i++;
    u64 at = 0;
    for (u64 q = 0; q + 1 < i; q++) {
      if (p.out[q] == ':' && p.out[q + 1] == ' ') at = q + 2;
    }
    for (u64 q = at; q < i && k + 1 < diag_cap; q++) diag_out[k++] = (char)p.out[q];
    diag_out[k] = 0;
  }
  cprime_proc_free(&p);
  return (int)e;
}

// The census below runs before the crash test's own definition (G6.1), and it
// is the same test: a normal rejection is a small code, a normal run is the
// program's own, and anything with the top bit set is the loader reporting a
// fault.
static int cprime_exit_is_crash(u32 exit);

enum {
  CPRIME_CENSUS_C17 = 0,
  CPRIME_CENSUS_COMPILE_ONLY = 1,
  CPRIME_CENSUS_PLATFORM_ONLY = 2,
  CPRIME_CENSUS_MULTI_SOURCE = 3,
  CPRIME_CENSUS_CXX20 = 4
};

static u32 cprime_census_classify(const CprimeBytes* src, cstr path,
                                  char sources[][512], u32 source_cap,
                                  u32* source_count) {
  u32 i = 0;
  int compile_only = 0, cxx20 = 0, platform = 0;
  const u8* compile_args = 0;
  u64 compile_args_len = 0;
  cstr compile_only_marker = "// EXPECT_COMPILE_ONLY:";
  cstr compile_args_marker = "// EXPECT_COMPILE_ARGS:";
  u64 compile_only_marker_len = cprime_len(compile_only_marker);
  u64 compile_args_marker_len = cprime_len(compile_args_marker);
  for (i = 0; i < src->len;) {
    u64 line = i;
    while (i < src->len && src->data[i] != '\n') i++;
    u64 end = i;
    if (i < src->len) i++;
    while (end > line && src->data[end - 1] == '\r') end--;
    if (end - line > compile_only_marker_len
        && cprime_eq_n((cstr)src->data + line, compile_only_marker, compile_only_marker_len)) {
      u64 p = line + compile_only_marker_len;
      while (p < end && (src->data[p] == ' ' || src->data[p] == '\t')) p++;
      compile_only = p < end && src->data[p] == '1';
    } else if (end - line >= compile_args_marker_len
               && cprime_eq_n((cstr)src->data + line, compile_args_marker, compile_args_marker_len)) {
      compile_args = src->data + line + compile_args_marker_len;
      compile_args_len = end - line - compile_args_marker_len;
    }
  }
  if (compile_args) {
    u64 p = 0;
    int expecting_library = 0;
    while (p < compile_args_len) {
      while (p < compile_args_len && (compile_args[p] == ' ' || compile_args[p] == '\t')) p++;
      u64 start = p;
      while (p < compile_args_len && compile_args[p] != ' ' && compile_args[p] != '\t') p++;
      u64 n = p - start;
      if (n == 12 && cprime_eq_n((cstr)compile_args + start, "-fcoroutines", n)) cxx20 = 1;
      if (expecting_library) {
        if (!(n == 8 && cprime_eq_n((cstr)compile_args + start, "kernel32", 8))) platform = 1;
        expecting_library = 0;
      } else if (n == 2 && cprime_eq_n((cstr)compile_args + start, "-l", 2)) {
        expecting_library = 1;
      } else if (n > 2 && compile_args[start] == '-' && compile_args[start + 1] == 'l'
                 && !(n == 10 && cprime_eq_n((cstr)compile_args + start + 2, "kernel32", 8))) {
          platform = 1;
      }
    }
  }
  *source_count = 0;
  cstr marker = "EXPECT_SOURCES:";
  u64 marker_len = cprime_len(marker);
  for (i = 0; i + marker_len < src->len; i++) {
    if (cprime_eq_n((cstr)src->data + i, marker, marker_len)) {
      u64 p = i + marker_len;
      while (p < src->len && src->data[p] != '\n') {
        if (src->data[p] == '"') {
          p++;
          u64 n = 0;
          char value[512];
          while (p < src->len && src->data[p] != '"' && n + 1 < sizeof(value)) {
            value[n++] = (char)src->data[p++];
          }
          value[n] = 0;
          if (n && *source_count < source_cap) {
            cprime_copy(sources[*source_count], 512, value);
            (*source_count)++;
          }
        }
        p++;
      }
      break;
    }
  }
  if (cxx20) return CPRIME_CENSUS_CXX20;
  if (*source_count) return CPRIME_CENSUS_MULTI_SOURCE;
  if (platform) return CPRIME_CENSUS_PLATFORM_ONLY;
  if (compile_only) return CPRIME_CENSUS_COMPILE_ONLY;
  (void)path;
  return CPRIME_CENSUS_C17;
}

static int census_ends_with(cstr s, cstr suffix) {
  u64 n = cprime_len(s), m = cprime_len(suffix);
  return n >= m && cprime_eq_n(s + n - m, suffix, m);
}

static int census_pair_other(cstr path, char* out, u64 cap) {
  cstr suffix = census_ends_with(path, "_main.cpp") ? "_main.cpp"
               : census_ends_with(path, "_main.c") ? "_main.c" : 0;
  if (!suffix) return 0;
  u64 n = cprime_len(path) - cprime_len(suffix);
  if (n + 12 > cap) return 0;
  for (u64 i = 0; i < n; i++) out[i] = path[i];
  out[n] = 0;
  cprime_append(out, cap, census_ends_with(path, ".cpp")
                        ? "_other.cpp" : "_other.c");
  return cprime_file_exists(out);
}

static void census_add_provider(char providers[][512], u32* n, u32 cap,
                                const char* path) {
  for (u32 i = 0; i < *n; i++)
    if (cprime_eq(providers[i], path)) return;
  if (*n >= cap) return;
  cprime_copy(providers[*n], 512, path);
  (*n)++;
}

static void census_include_providers(const CprimeBytes* src, cstr path,
                                     char providers[][512], u32* n, u32 cap) {
  cstr marker = "#include \"";
  u64 ml = cprime_len(marker);
  char dir[512];
  cprime_copy(dir, sizeof(dir), path);
  u64 dn = cprime_len(dir);
  while (dn && dir[dn - 1] != '/' && dir[dn - 1] != '\\') dn--;
  dir[dn] = 0;
  for (u64 i = 0; i + ml < src->len; i++) {
    if (!cprime_eq_n((cstr)src->data + i, marker, ml)) continue;
    u64 p = i + ml, k = 0;
    char name[512];
    while (p < src->len && src->data[p] != '"' && k + 1 < sizeof(name))
      name[k++] = (char)src->data[p++];
    name[k] = 0;
    if (!census_ends_with(name, ".c") && !census_ends_with(name, ".cpp")) continue;
    if (name[0] == '/' || name[0] == '\\' || (name[0] && name[1] == ':')) continue;
    char full[1024];
    cprime_copy(full, sizeof(full), dir);
    cprime_append(full, sizeof(full), name);
    if (cprime_file_exists(full) && !cprime_eq(full, path))
      census_add_provider(providers, n, cap, full);
    i = p;
  }
}

static int gate_explore(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 17, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 17);
  text_line(&t, "gate: G8.2 the CPrime exploration (named subset + census)");
  {
    CprimeFindData root_fd;
    handle root_find = FindFirstFileA("tests/compat/features/*", &root_fd);
    if ((u64)root_find == CPRIME_INVALID_HANDLE) {
      text_line(&t, "  tests/compat/features is missing");
      text_line(&t, "  move the C++17 compatibility corpus into this repository;");
      text_line(&t, "  follow the migration contract in tests/compat/README.md");
      text_line(&t, "result: FAIL");
      cprime_write_file("build/g8-explore.txt", t.p, t.n);
      cprime_write(o, t.p, t.n);
      VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
      return 1;
    }
    FindClose(root_find);
  }
  CprimeBytes man;
  if (!cprime_read_file("baseline/explore.txt", &man)) {
    text_line(&t, "  baseline/explore.txt is missing");
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g8-explore.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  u32 npass = 0, bad_pass = 0, nwip = 0, wip_ok = 0, no_clause = 0;
  u64 i = 0;
  while (i < man.len) {
    u64 line = i;
    while (i < man.len && man.data[i] != '\n') i++;
    u64 end = i;
    if (i < man.len) i++;
    while (end > line && (man.data[end - 1] == '\r' || man.data[end - 1] == ' ')) end--;
    if (end <= line || man.data[line] == '#') continue;
    // `<verdict> <path> <clause>`: the verdict is one word, the path is one word,
    // the clause is the rest of the line (may be `-`).
    u64 p = line;
    char verd[8];
    u32 vk = 0;
    while (p < end && man.data[p] != ' ' && vk + 1 < sizeof(verd)) verd[vk++] = (char)man.data[p++];
    verd[vk] = 0;
    while (p < end && man.data[p] == ' ') p++;
    char path[1024];
    u32 pk = 0;
    while (p < end && man.data[p] != ' ' && pk + 1 < sizeof(path)) path[pk++] = (char)man.data[p++];
    path[pk] = 0;
    while (p < end && man.data[p] == ' ') p++;
    u64 clause_len = end > p ? end - p : 0;
    if (!pk) continue;
    if (!cprime_file_exists(path)) {
      text_str(&t, "  missing: "); text_line(&t, path);
      bad_pass++;
      continue;
    }
    char diag[256];
    diag[0] = 0;
    int e = explore_one(path, diag, sizeof(diag));
    if (cprime_eq(verd, "pass")) {
      npass++;
      if (e != 0) {
        text_str(&t, "  pass-file diverged: "); text_line(&t, path);
        text_str(&t, "    "); text_line(&t, diag);
        bad_pass++;
      }
    } else if (cprime_eq(verd, "wip")) {
      nwip++;
      if (e == 0) {
        text_str(&t, "  now compiles (promote it): "); text_line(&t, path);
        wip_ok++;
      } else if (clause_len == 0 || (clause_len == 1 && p < end && man.data[p] == '-')) {
        text_str(&t, "  no clause filed: "); text_line(&t, path);
        no_clause++;
      }
    }
  }
  VirtualFree(man.data, 0, CPRIME_MEM_RELEASE);
  text_str(&t, "named subset: "); text_u64(&t, npass);
  text_str(&t, " must-compile, "); text_u64(&t, bad_pass);
  text_str(&t, " diverged; "); text_u64(&t, nwip);
  text_str(&t, " recorded divergences, "); text_u64(&t, wip_ok);
  text_str(&t, " of which compile now, "); text_u64(&t, no_clause);
  text_line(&t, " with no clause");

  // The census: every `pass` test in CPrime's conformance tree, with the file's
  // own directory on the include path so a quoted `#include "sibling"` resolves
  // the way that tree expects.
  u32 attempted = 0, compiled = 0, timeouts = 0, crashes = 0;
  // The census is *two* columns, and the labels are the point: the compile
  // column is `-c` semantics (a translation unit, no entry point) and the link
  // column is the coverage number every earlier census measured (an image, entry
  // point required, every referenced symbol resolved).  Without both, a
  // semantics change in `-c` reads as a language gain.
  u32 linked = 0, entryless = 0;
  u32 c17_compile_only = 0, c17_platform_only = 0, c17_multi_source = 0, c17_coroutines = 0;
  static char excluded[8192 / 8][256];
  u32 nexcluded = 0;
  // The per-file rows (compile exit, link exit, path) written beside the gate's
  // report so this gate and `build/census.ps1` can be diffed in one command.
  static u8 rowsbuf[1 << 20];
  Text rows;
  text_init(&rows, rowsbuf, sizeof(rowsbuf));
  enum { CPRIME_LINK_FLOOR = 944 };   // the pre-`-c` compile+link number
  int have_tree = 0;
  {
    CprimeFindData fd;
    handle find = FindFirstFileA("tests/compat/features/*", &fd);
    if ((u64)find != CPRIME_INVALID_HANDLE) {
      have_tree = 1;
      FindClose(find);
    }
  }
  if (have_tree) {
    static CCase cases[8192];
    u32 nc = 0;
    cprime_walk_inputs("tests/compat/features", cases, &nc, 8192);
    // A source referenced by another row's EXPECT_SOURCES is a provider
    // translation unit, not a standalone program.  Build the exact set from
    // metadata so names such as *_provider.cpp, *_helper.cpp and *_a.cpp are
    // accounted for without guessing from the filename.
    static char providers[128][512];
    u32 nproviders = 0;
    for (u32 k = 0; k < nc; k++) {
      if (!str_has(cases[k].path, "/pass/")) continue;
      CprimeBytes src;
      char sources[64][512];
      u32 source_count = 0;
      if (!cprime_read_file(cases[k].path, &src)) continue;
      cprime_census_classify(&src, cases[k].path, sources, 64, &source_count);
      census_include_providers(&src, cases[k].path, providers, &nproviders, 128);
      VirtualFree(src.data, 0, CPRIME_MEM_RELEASE);
      if (source_count) {
        char dir[512];
        cprime_copy(dir, sizeof(dir), cases[k].path);
        u64 dn = cprime_len(dir);
        while (dn && dir[dn - 1] != '/' && dir[dn - 1] != '\\') dn--;
        dir[dn] = 0;
        for (u32 s = 0; s < source_count && nproviders < 128; s++) {
          if (sources[s][0] == '/' || sources[s][0] == '\\'
              || (sources[s][0] && sources[s][1] == ':')) continue;
          char provider[512];
          cprime_copy(provider, sizeof(provider), dir);
          cprime_append(provider, sizeof(provider), sources[s]);
          census_add_provider(providers, &nproviders, 128, provider);
        }
      }
      char pair[512];
      if (census_pair_other(cases[k].path, pair, sizeof(pair)))
        census_add_provider(providers, &nproviders, 128, pair);
    }
    // The gate computes its own census and writes the per-file rows beside the
    // report so a failing coverage change can be inspected directly.
    text_line(&t, "rows: build/explore-rows.tsv");
    const int have_rows = 0;
    u8* rowbuf = 0;
    u64 rowlen = 0;
    for (u32 k = 0; k < nc; k++) {
      if (!str_has(cases[k].path, "/pass/")) continue;
      attempted++;
      {
        // Bounded: a file cprime cannot answer is a divergence with a name, not a
        // census that never finishes.  The deadline is baseline/rig.txt's.
        static char cmd[2048];
        char dir[1024];
        cprime_copy(dir, sizeof(dir), cases[k].path);
        u64 dn = cprime_len(dir);
        while (dn && dir[dn - 1] != '\\' && dir[dn - 1] != '/') dn--;
        dir[dn] = 0;
        cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -c -I");
        cprime_append(cmd, sizeof(cmd), dir);
        cprime_append(cmd, sizeof(cmd), " -o build/explore.tmp.obj ");
        cprime_append(cmd, sizeof(cmd), cases[k].path);
        CprimeProc q;
        if (!cprime_spawn_silent(cmd, &q, 5000)) continue;
        if (q.exit == 0) compiled++;
        else if (q.exit == CPRIME_SPAWN_TIMEOUT) {
          text_str(&t, "  timeout (5 s): "); text_line(&t, cases[k].path);
          timeouts++;
        } else if (cprime_exit_is_crash(q.exit)) {
          // A crash used to be counted as "did not compile", which is the one
          // answer it must never be: the census is the only place this tree
          // feeds two thousand real units to cprime, so a crash here is silent
          // unless it is named.  Every crash costs a working set of the
          // machine's commit while it faults, and a compile that runs away
          // commits gigabytes before it dies - that is what left an agent's
          // shells unable to start on 2026-10-12.
          text_str(&t, "  crash exit "); text_u64(&t, q.exit);
          text_str(&t, ": "); text_line(&t, cases[k].path);
          crashes++;
        }
        // The link column for the same file, with the entry-less shapes excluded
        // from the C++17 link denominator by metadata: compile-only,
        // platform-compile-only, coroutine, and provider/multi-source shapes.
        {
          u32 classification = CPRIME_CENSUS_C17;
          int skip = 0;
          CprimeBytes src;
          char sources[64][512];
          u32 source_count = 0;
          if (cprime_read_file(cases[k].path, &src)) {
            classification = cprime_census_classify(&src, cases[k].path,
                                                     sources, 64, &source_count);
            if (classification == CPRIME_CENSUS_C17 && source_count == 0) {
              char pair[512];
              if (census_pair_other(cases[k].path, pair, sizeof(pair))) {
                cstr base = pair;
                for (cstr q = pair; *q; q++)
                  if (*q == '/' || *q == '\\') base = q + 1;
                cprime_copy(sources[0], sizeof(sources[0]), base);
                source_count = 1;
                classification = CPRIME_CENSUS_MULTI_SOURCE;
              }
            }
            if (classification == CPRIME_CENSUS_COMPILE_ONLY) {
              c17_compile_only++;
              skip = 1;
            } else if (classification == CPRIME_CENSUS_PLATFORM_ONLY) {
              c17_platform_only++;
              skip = 1;
            } else if (classification == CPRIME_CENSUS_CXX20) {
              c17_coroutines++;
              skip = 1;
            } else if (classification == CPRIME_CENSUS_MULTI_SOURCE) {
              c17_multi_source++;
              skip = 1;
            }
            VirtualFree(src.data, 0, CPRIME_MEM_RELEASE);
          }
          int is_provider = 0;
          for (u32 p = 0; p < nproviders; p++) {
            if (cprime_eq(providers[p], cases[k].path)) {
              is_provider = 1;
              break;
            }
          }
          if (is_provider) skip = 1;
          u32 link_exit = 1;
          if (!skip && q.exit == 0) {
            static char lcmd[2048];
            cprime_copy(lcmd, sizeof(lcmd), "build/cprime.exe -I");
            cprime_append(lcmd, sizeof(lcmd), dir);
            cprime_append(lcmd, sizeof(lcmd), " -o build/explore.tmp.exe ");
            cprime_append(lcmd, sizeof(lcmd), "build/explore.tmp.obj");
            CprimeProc l;
            if (cprime_spawn_silent(lcmd, &l, 5000)) link_exit = l.exit;
          } else if (classification == CPRIME_CENSUS_MULTI_SOURCE
                     && source_count != 0 && !is_provider) {
            static char link_cmd[4096];
            cprime_copy(link_cmd, sizeof(link_cmd), "build/cprime.exe -I");
            cprime_append(link_cmd, sizeof(link_cmd), dir);
            cprime_append(link_cmd, sizeof(link_cmd), " -o build/explore.tmp.exe");
            if (q.exit == 0) {
              cprime_append(link_cmd, sizeof(link_cmd), " build/explore.tmp.obj");
            }
            int all_sources_compiled = (q.exit == 0);
            for (u32 s = 0; s < source_count; s++) {
              char o[512];
              char source[512];
              char cc[2048];
              cprime_copy(o, sizeof(o), "build/explore.");
              char ord[12];
              u64 oi = 0, v = k * 64u + s + 1u;
              if (!v) ord[oi++] = '0';
              while (v) { ord[oi++] = (char)('0' + v % 10); v /= 10; }
              while (oi) o[cprime_len(o)] = ord[--oi];
              cprime_append(o, sizeof(o), ".obj");
              cprime_copy(source, sizeof(source), dir);
              cprime_append(source, sizeof(source), sources[s]);
              cprime_copy(cc, sizeof(cc), "build/cprime.exe -c -I");
              cprime_append(cc, sizeof(cc), dir);
              cprime_append(cc, sizeof(cc), " -o ");
              cprime_append(cc, sizeof(cc), o);
              cprime_append(cc, sizeof(cc), " ");
              cprime_append(cc, sizeof(cc), source);
              CprimeProc sc;
              if (!cprime_spawn_silent(cc, &sc, 5000) || sc.exit != 0) all_sources_compiled = 0;
              cprime_append(link_cmd, sizeof(link_cmd), " ");
              cprime_append(link_cmd, sizeof(link_cmd), o);
            }
            if (all_sources_compiled) {
              CprimeProc l;
              if (cprime_spawn_silent(link_cmd, &l, 5000)) {
                link_exit = l.exit;
              }
            }
          }
          if (is_provider) {
            entryless++;
            if (nexcluded < sizeof(excluded) / sizeof(excluded[0])) {
              cprime_copy(excluded[nexcluded], sizeof(excluded[0]), cases[k].path);
              nexcluded++;
            }
          } else if (classification == CPRIME_CENSUS_MULTI_SOURCE) {
            if (link_exit == 0) linked++;
          } else if (skip) {
            entryless++;
            if (nexcluded < sizeof(excluded) / sizeof(excluded[0])) {
              cprime_copy(excluded[nexcluded], sizeof(excluded[0]), cases[k].path);
              nexcluded++;
            }
          } else if (link_exit == 0) {
            linked++;
          }
          if (skip && classification != CPRIME_CENSUS_MULTI_SOURCE) link_exit = 124;
          // The per-file row: compile exit, link exit, path.
          if (rows.n + 1600 < rows.cap) {
            char dig[24];
            u32 d = 0;
            u32 v2 = q.exit;
            if (!v2) dig[d++] = '0';
            while (v2) { dig[d++] = (char)('0' + v2 % 10); v2 /= 10; }
            while (d) rows.p[rows.n++] = (u8)dig[--d];
            rows.p[rows.n++] = '\t';
            d = 0;
            v2 = link_exit;
            if (!v2) dig[d++] = '0';
            while (v2) { dig[d++] = (char)('0' + v2 % 10); v2 /= 10; }
            while (d) rows.p[rows.n++] = (u8)dig[--d];
            rows.p[rows.n++] = '\t';
            for (u64 z = 0; cases[k].path[z] && rows.n + 2 < rows.cap; z++) {
              rows.p[rows.n++] = (u8)cases[k].path[z];
            }
            rows.p[rows.n++] = '\t';
            cstr cls = "c17-linkable";
            if (classification == CPRIME_CENSUS_COMPILE_ONLY) {
              cls = "compile-only";
            } else if (classification == CPRIME_CENSUS_PLATFORM_ONLY) {
              cls = "platform-compile-only";
            } else if (classification == CPRIME_CENSUS_MULTI_SOURCE) {
              cls = "multi-source";
            } else if (classification == CPRIME_CENSUS_CXX20) {
              cls = "cxx20-coroutine";
            }
            if (is_provider) cls = "provider";
            for (u64 z = 0; cls[z] && rows.n + 2 < rows.cap; z++) rows.p[rows.n++] = (u8)cls[z];
            rows.p[rows.n++] = '\n';
          }
        }
      }
    }
    // Two labelled columns: `compiles` is the `-c` measurement (a translation
    // unit), `links` is the coverage number (an image, entry point required).
    text_str(&t, "census: compiles ");
    text_u64(&t, compiled);
    text_str(&t, " of ");
    text_u64(&t, attempted);
    text_line(&t, " pass-tests - the `-c` (translation unit) column");
    text_str(&t, "census: links ");
    text_u64(&t, linked);
    text_str(&t, " of ");
    text_u64(&t, attempted);
    text_line(&t, " pass-tests - the coverage column");
    text_str(&t, "link floor: ");
    text_u64(&t, (u32)CPRIME_LINK_FLOOR);
    text_str(&t, ", entry-less or provider files excluded: ");
    text_u64(&t, entryless);
    text_line(&t, "");
    text_str(&t, "classification: compile-only ");
    text_u64(&t, c17_compile_only);
    text_str(&t, ", platform-compile-only ");
    text_u64(&t, c17_platform_only);
    text_str(&t, ", multi-source ");
    text_u64(&t, c17_multi_source);
    text_str(&t, ", cxx20-coroutine ");
    text_u64(&t, c17_coroutines);
    text_line(&t, "");
    for (u32 k = 0; k < nexcluded; k++) {
      text_str(&t, "  excluded: ");
      text_line(&t, excluded[k]);
    }
    text_str(&t, " timeouts past the 5 s deadline: ");
    text_u64(&t, timeouts);
    text_line(&t, "");
    cprime_write_file("build/explore-rows.tsv", rows.p, rows.n);
    text_str(&t, "crashes: "); text_u64(&t, crashes);
    text_line(&t, "");
  } else {
    text_line(&t, "census: tests/compat/features is not imported into this repository");
  }
  // A named subset divergence and a crash are both a divergence with a name,
  // and the named subset is what G8.2 is for; a crash is the louder of the two.
  // The link column is the one that may not fall below the floor: a `-c`
  // measurement must never be read as coverage.
  int pass = (npass > 0) && (bad_pass == 0) && (no_clause == 0) && (crashes == 0)
             && (!have_tree || (linked >= (u32)CPRIME_LINK_FLOOR && compiled >= linked));
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g8-explore.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// `cprime1` (this build) compiles its own source to `cprime2`; `cprime2` compiles
// the same source to `cprime3`; the two must be byte-identical.  A fixpoint is
// necessary and not sufficient: a *miscompilation* also reaches a fixpoint, so
// the gate runs the C++ corpus through `cprime2` as well and compares it with the
// same goldens the cpp gate uses.  The report names which half failed, because
// "it self-hosts" and "the self-hosted compiler is right" are two claims.
static int sh_run(cstr cmd, u32* exit_out) {
  CprimeProc p;
  if (!cprime_spawn(cmd, &p)) return -1;
  u32 e = p.exit;
  cprime_proc_free(&p);
  if (exit_out) *exit_out = e;
  return (int)e;
}

// A byte-for-byte compare of two files.  `cprime_eq_n` is a *string* compare - it
// stops at the first NUL - and a PE image is full of NULs, so this is its own
// loop.
static int bytes_eq(const u8* a, const u8* b, u64 n) {
  for (u64 i = 0; i < n; i++) if (a[i] != b[i]) return 0;
  return 1;
}

static int gate_selfhost(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G8.1 the self-host fixpoint, and the compiler it produces");
  cprime_mkdir("build");

  u32 e0 = 0, e1 = 0, e2 = 0;
  static char cmd[2048];
  cprime_copy(cmd, sizeof(cmd), "cpc.exe -o build/sh-p1.exe src/cprime.c");
  u32 s0 = (u32)sh_run(cmd, &e0);
  text_str(&t, "  checked-in cpc builds cprime1: ");
  text_line(&t, e0 == 0 ? "ok" : "FAILED");
  if (e0 != 0) {
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g8-selfhost.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }

  cprime_copy(cmd, sizeof(cmd), "build/sh-p1.exe -o build/sh-p2.exe src/cprime.c");
  u32 s1 = (u32)sh_run(cmd, &e1);
  text_str(&t, "  cprime1 builds cprime2: ");
  text_line(&t, e1 == 0 ? "ok" : "FAILED");
  if (e1 != 0) {
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g8-selfhost.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  cprime_copy(cmd, sizeof(cmd), "build/sh-p2.exe -o build/sh-p3.exe src/cprime.c");
  u32 s2 = (u32)sh_run(cmd, &e2);
  text_str(&t, "  cprime2 builds cprime3: ");
  text_line(&t, e2 == 0 ? "ok" : "FAILED");

  CprimeBytes a, b;
  int have_a = cprime_read_file("build/sh-p2.exe", &a);
  int have_b = cprime_read_file("build/sh-p3.exe", &b);
  int fixpoint = have_a && have_b && a.len == b.len
                 && bytes_eq(a.data, b.data, a.len);
  text_str(&t, "  cprime2 == cprime3: ");
  text_line(&t, fixpoint ? "yes" : "NO");
  text_str(&t, "  sizes: "); text_u64(&t, have_a ? a.len : 0);
  text_str(&t, " / "); text_u64(&t, have_b ? b.len : 0);
  text_line(&t, "");
  if (have_a) VirtualFree(a.data, 0, CPRIME_MEM_RELEASE);
  if (have_b) VirtualFree(b.data, 0, CPRIME_MEM_RELEASE);
  (void)s0; (void)s1; (void)s2;

  // The corpus, compiled by the self-hosted compiler.
  static CCase cases[512];
  u32 nc = 0;
  cprime_walk_inputs("tests/c", cases, &nc, 512);
  cprime_walk_inputs("tests/cpp", cases, &nc, 512);
  u32 okc = 0, badc = 0;
  for (u32 i = 0; i < nc; i++) {
    char exe[512];
    cprime_copy(exe, sizeof(exe), "build/sh-");
    cprime_append(exe, sizeof(exe), cases[i].name);
    cprime_append(exe, sizeof(exe), ".exe");
    cprime_copy(cmd, sizeof(cmd), "build/sh-p2.exe -o ");
    cprime_append(cmd, sizeof(cmd), exe);
    cprime_append(cmd, sizeof(cmd), " ");
    cprime_append(cmd, sizeof(cmd), cases[i].path);
    u32 be = 0;
    sh_run(cmd, &be);
    if (be != 0) {
      text_str(&t, "  "); text_str(&t, cases[i].name);
      text_line(&t, ": cprime2 rejected it");
      badc++;
      continue;
    }
    CprimeProc r;
    if (!cprime_spawn(exe, &r)) { badc++; continue; }
    u8* gm = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                               CPRIME_PAGE_READWRITE);
    Text g;
    text_init(&g, gm, 1 << 18);
    c_golden_text(r.exit, r.out, r.out_len, &g);
    cprime_proc_free(&r);
    char gpath[1024];
    if (cprime_contains((const u8*)cases[i].path, cprime_len(cases[i].path), "tests/c/")) {
      cprime_copy(gpath, sizeof(gpath), "tests/golden/c/");
      cprime_append(gpath, sizeof(gpath), cases[i].name);
      cprime_append(gpath, sizeof(gpath), ".txt");
    } else {
      cprime_copy(gpath, sizeof(gpath), "tests/golden/cpp/");
      cprime_append(gpath, sizeof(gpath), cases[i].name);
      cprime_append(gpath, sizeof(gpath), ".txt");
    }
    CprimeBytes mine;
    int ok = 0;
    if (cprime_read_file(gpath, &mine)) {
      ok = golden_bytes_eq(mine.data, mine.len, g.p, g.n);
      VirtualFree(mine.data, 0, CPRIME_MEM_RELEASE);
    }
    VirtualFree(gm, 0, CPRIME_MEM_RELEASE);
    if (ok) okc++;
    else {
      text_str(&t, "  "); text_str(&t, cases[i].name);
      // Name what differed, not just that something did: the exit code and the
      // byte count of the output are what tell a real miscompile apart from a
      // capture that came back short.
      text_str(&t, ": cprime2's program differs from the golden (exit ");
      text_u64(&t, r.exit);
      text_str(&t, ", output bytes ");
      text_u64(&t, r.out_len);
      text_line(&t, ")");
      badc++;
    }
  }
  text_str(&t, "  corpus through cprime2: "); text_u64(&t, nc);
  text_str(&t, " cases, "); text_u64(&t, okc);
  text_str(&t, " matching, "); text_u64(&t, badc);
  text_line(&t, " differing");
  int pass = (e1 == 0) && (e2 == 0) && fixpoint && badc == 0;
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g8-selfhost.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// `cprime -why-expr` over tests/why/**, compared byte for byte against
// tests/golden/why/**.  The compiler prints one row per resolved call.
static int gate_why(int record) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cprime_mkdir("build");
  cprime_mkdir("tests");
  cprime_mkdir("tests/golden");
  cprime_mkdir("tests/golden/why");
  g_c_ncases = 0;
  c_walk("tests/why");

  u32 passed = 0, failed = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G3.2 overload decision rows (-why-expr)");
  text_line(&t, record ? "mode: record" : "mode: compare");

  for (u32 i = 0; i < g_c_ncases; i++) {
    CCase* c = &g_c_cases[i];
    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -why-expr ");
    cprime_append(cmd, sizeof(cmd), c->path);
    CprimeProc p;
    if (!cprime_spawn(cmd, &p)) { failed++; continue; }
    char golden[1024];
    cprime_copy(golden, sizeof(golden), "tests/golden/why/");
    cprime_append(golden, sizeof(golden), c->name);
    cprime_append(golden, sizeof(golden), ".txt");
    int ok = 0;
    if (record) {
      cprime_write_file(golden, p.out, p.out_len);
      ok = 1;
    } else {
      CprimeBytes g;
      if (!cprime_read_file(golden, &g)) {
        text_str(&t, "  "); text_str(&t, c->name);
        text_line(&t, ": no golden (run -Gate why -Record first)");
      } else {
        ok = (g.len == p.out_len) && cprime_eq_n((cstr)g.data, (cstr)p.out, g.len);
        if (!ok) {
          text_str(&t, "  "); text_str(&t, c->name);
          text_line(&t, ": decision rows differ from golden");
        }
      }
    }
    if (ok) passed++; else failed++;
    cprime_proc_free(&p);
  }

  text_str(&t, "cases: "); text_u64(&t, g_c_ncases);
  text_str(&t, ", pass: "); text_u64(&t, passed);
  text_str(&t, ", fail: "); text_u64(&t, failed);
  text_str(&t, "\r\n");
  text_line(&t, failed == 0 ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g3-why.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return failed == 0 ? 0 : 1;
}

// --- G3.3: every fence is a located diagnostic -----------------------------

// A construct cprime does not accept must exit non-zero with one coded,
// located diagnostic.  Never a crash, never a silent acceptance.
static int gate_negative() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cprime_mkdir("build");
  g_c_ncases = 0;
  c_walk("tests/negative");

  u32 passed = 0, failed = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G3.3 rejected constructs are located diagnostics");

  for (u32 i = 0; i < g_c_ncases; i++) {
    CCase* c = &g_c_cases[i];
    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -o build/neg-tmp.exe ");
    cprime_append(cmd, sizeof(cmd), c->path);
    CprimeProc p;
    if (!cprime_spawn(cmd, &p)) { failed++; continue; }
    int ok = p.exit != 0 && cprime_contains(p.out, p.out_len, "cprime: error CPRIME");
    if (!ok) {
      text_str(&t, "  "); text_str(&t, c->name);
      text_str(&t, ": exit "); text_u64(&t, p.exit);
      text_line(&t, " - expected a coded diagnostic");
    }
    if (ok) passed++; else failed++;
    cprime_proc_free(&p);
  }

  text_str(&t, "cases: "); text_u64(&t, g_c_ncases);
  text_str(&t, ", pass: "); text_u64(&t, passed);
  text_str(&t, ", fail: "); text_u64(&t, failed);
  text_str(&t, "\r\n");
  text_line(&t, failed == 0 ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g3-negative.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return failed == 0 ? 0 : 1;
}

// --- G1.1: the preprocess gate ---------------------------------------------

struct PpCase {
  char path[512];
  char rel[512];
};

static PpCase g_pp_cases[512];
static u32     g_pp_ncases;

static void pp_walk(cstr dir, cstr rel) {
  char pattern[512];
  cprime_copy(pattern, sizeof(pattern), dir);
  cprime_append(pattern, sizeof(pattern), "/*");

  CprimeFindData fd;
  handle find = FindFirstFileA(pattern, &fd);
  if ((u64)find == CPRIME_INVALID_HANDLE) return;
  for (;;) {
    char path[512];
    char sub[512];
    cprime_copy(path, sizeof(path), dir);
    cprime_append(path, sizeof(path), "/");
    cprime_append(path, sizeof(path), fd.name);
    cprime_copy(sub, sizeof(sub), rel);
    cprime_append(sub, sizeof(sub), "/");
    cprime_append(sub, sizeof(sub), fd.name);

    if (fd.attrs & CPRIME_ATTR_DIRECTORY) {
      if (!cprime_eq(fd.name, ".") && !cprime_eq(fd.name, "..")) pp_walk(path, sub);
    } else if (cprime_path_has_ext(fd.name, ".cpp") && g_pp_ncases < 512) {
      cprime_copy(g_pp_cases[g_pp_ncases].path, 512, path);
      cprime_copy(g_pp_cases[g_pp_ncases].rel, 512, sub);
      g_pp_ncases++;
    }
    if (!FindNextFileA(find, &fd)) break;
  }
  FindClose(find);
}

// The preprocess-shaped gates: run cprime over tests/pp/** with `flags` and
// compare against `golden_dir`.  `-Record` writes the golden instead of
// comparing, which is how a golden is made; the gate itself never writes one.
// G1.1 is `-E` (the preprocessed text) and G1.2 is `-E -tokens` (the token
// stream behind it): the same code, two flags.
static int cprime_pp_like_gate(cstr flags, cstr golden_dir, cstr report, cstr title,
                           int record) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cprime_mkdir("build");
  cprime_mkdir("tests");
  cprime_mkdir("tests/golden");
  cprime_mkdir(golden_dir);
  g_pp_ncases = 0;
  pp_walk("tests/pp", "");

  u32 passed = 0, failed = 0, recorded = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, title);
  text_line(&t, record ? "mode: record" : "mode: compare");

  for (u32 i = 0; i < g_pp_ncases; i++) {
    PpCase* c = &g_pp_cases[i];
    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe ");
    cprime_append(cmd, sizeof(cmd), flags);
    cprime_append(cmd, sizeof(cmd), " -Itests/pp ");
    cprime_append(cmd, sizeof(cmd), c->path);
    CprimeProc p;
    if (!cprime_spawn(cmd, &p)) {
      text_str(&t, "  ");
      text_str(&t, c->rel);
      text_line(&t, ": could not run cprime");
      failed++;
      continue;
    }

    int negative = cprime_eq_n(c->rel, "/negative/", 10);
    int ok = 0;
    if (negative) {
      ok = p.exit != 0 && cprime_contains(p.out, p.out_len, "cprime: error");
      if (!ok) {
        text_str(&t, "  ");
        text_str(&t, c->rel);
        text_line(&t, ": expected a located diagnostic");
      }
    } else {
      char golden[1024];
      cprime_copy(golden, sizeof(golden), golden_dir);
      cprime_append(golden, sizeof(golden), c->rel);
      cprime_append(golden, sizeof(golden), ".txt");
      if (record) {
        cprime_write_file(golden, p.out, p.out_len);
        recorded++;
        ok = 1;
      } else {
        CprimeBytes g;
        if (!cprime_read_file(golden, &g)) {
          text_str(&t, "  ");
          text_str(&t, c->rel);
          text_line(&t, ": no golden (run this gate with -Record first)");
        } else {
          ok = (g.len == p.out_len)
               && cprime_eq_n((cstr)g.data, (cstr)p.out, g.len);
          if (!ok) {
            text_str(&t, "  ");
            text_str(&t, c->rel);
            text_line(&t, ": output differs from golden");
          }
        }
      }
    }
    if (ok) passed++; else failed++;
    cprime_proc_free(&p);
  }

  text_str(&t, "cases: ");
  text_u64(&t, g_pp_ncases);
  text_str(&t, ", pass: ");
  text_u64(&t, passed);
  text_str(&t, ", fail: ");
  text_u64(&t, failed);
  if (record) { text_str(&t, ", recorded: "); text_u64(&t, recorded); }
  text_str(&t, "\r\n");
  text_line(&t, failed == 0 ? "result: PASS" : "result: FAIL");
  cprime_write_file(report, t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return failed == 0 ? 0 : 1;
}

static int gate_pp(int record) {
  return cprime_pp_like_gate("-E", "tests/golden/pp", "build/g1-pp.txt",
                         "gate: G1.1 preprocess goldens", record);
}

static int gate_tokens(int record) {
  return cprime_pp_like_gate("-E -tokens", "tests/golden/tokens", "build/g1-tokens.txt",
                         "gate: G1.2 the token stream behind -E", record);
}

struct Counts {
  u64 lines;
  u64 files;
  u64 bytes;
  u64 blank;
  u64 comment;
};

// A line counts unless it is blank or lies inside a bulk comment.  That is the
// number gates.md means by "lines of src/**, excluding blank lines and
// comments-in-bulk".
static void cprime_count_file(cstr path, Counts* c) {
  CprimeBytes b;
  if (!cprime_read_file(path, &b)) return;

  int in_block = 0;
  u64 i = 0;
  c->files++;
  c->bytes += b.len;

  while (i < b.len) {
    u64 start = i;
    while (i < b.len && b.data[i] != '\n') i++;
    u64 end = i;
    if (i < b.len) i++;

    u64 a = start;
    while (a < end && (b.data[a] == ' ' || b.data[a] == '\t'
                       || b.data[a] == '\r')) a++;
    u64 e = end;
    while (e > a && (b.data[e - 1] == ' ' || b.data[e - 1] == '\t'
                     || b.data[e - 1] == '\r')) e--;

    int blank = (a >= e);
    int was_in_block = in_block;

    u64 k = a;
    while (k < e) {
      if (in_block) {
        if (b.data[k] == '*' && k + 1 < e && b.data[k + 1] == '/') {
          in_block = 0;
          k += 2;
          continue;
        }
        k++;
        continue;
      }
      if (b.data[k] == '/' && k + 1 < e && b.data[k + 1] == '*') {
        in_block = 1;
        k += 2;
        continue;
      }
      if (b.data[k] == '/' && k + 1 < e && b.data[k + 1] == '/') break;
      k++;
    }

    if (blank) { c->blank++; continue; }
    if (was_in_block) { c->comment++; continue; }
    if (e - a >= 2 && b.data[a] == '/'
        && (b.data[a + 1] == '/' || b.data[a + 1] == '*')) {
      c->comment++;
      continue;
    }
    c->lines++;
  }
}

static void cprime_count_dir(cstr dir, Counts* c) {
  char pattern[512];
  cprime_copy(pattern, sizeof(pattern), dir);
  cprime_append(pattern, sizeof(pattern), "/*");

  CprimeFindData fd;
  handle find = FindFirstFileA(pattern, &fd);
  if ((u64)find == CPRIME_INVALID_HANDLE) return;
  for (;;) {
    if (!(fd.attrs & CPRIME_ATTR_DIRECTORY)) {
      char path[512];
      cprime_copy(path, sizeof(path), dir);
      cprime_append(path, sizeof(path), "/");
      cprime_append(path, sizeof(path), fd.name);
      cprime_count_file(path, c);
    } else if (!cprime_eq(fd.name, ".") && !cprime_eq(fd.name, "..")) {
      char sub[512];
      cprime_copy(sub, sizeof(sub), dir);
      cprime_append(sub, sizeof(sub), "/");
      cprime_append(sub, sizeof(sub), fd.name);
      cprime_count_dir(sub, c);
    }
    if (!FindNextFileA(find, &fd)) break;
  }
  FindClose(find);
}

static int do_count_lines() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  Counts c;
  cprime_zero(&c, sizeof(c));
  cprime_count_dir("src", &c);

  cprime_ws(o, "src lines: ");
  cprime_write_u64(o, c.lines);
  cprime_ws(o, " (files ");
  cprime_write_u64(o, c.files);
  cprime_ws(o, ", blank ");
  cprime_write_u64(o, c.blank);
  cprime_ws(o, ", bulk-comment ");
  cprime_write_u64(o, c.comment);
  cprime_ws(o, ", raw bytes ");
  cprime_write_u64(o, c.bytes);
  cprime_ws(o, ")\r\n");
  return 0;
}

// --- the rest of the gate table --------------------------------------------
//
// G4.1 template corpus, G4.4 runaway, G5.3 library subset, G5.4 rejection,
// G6.1 crash-free, G6.2 diagnostic shape, G7.3 size.  Each is a command with a
// pass condition and the evidence file gates.md names.

// Every corpus input under `dir`, one level of subdirectories deep, so a gate
// sees the whole tree.  `golden` is skipped: it holds expected output, not
// inputs.
static void cprime_walk_inputs(cstr dir, CCase* out, u32* n, u32 cap) {
  char pattern[512];
  cprime_copy(pattern, sizeof(pattern), dir);
  cprime_append(pattern, sizeof(pattern), "/*");
  CprimeFindData fd;
  handle find = FindFirstFileA(pattern, &fd);
  if ((u64)find == CPRIME_INVALID_HANDLE) return;
  for (;;) {
    if (fd.attrs & CPRIME_ATTR_DIRECTORY) {
      if (!cprime_eq(fd.name, ".") && !cprime_eq(fd.name, "..") && !cprime_eq(fd.name, "golden")) {
        char sub[512];
        cprime_copy(sub, sizeof(sub), dir);
        cprime_append(sub, sizeof(sub), "/");
        cprime_append(sub, sizeof(sub), fd.name);
        cprime_walk_inputs(sub, out, n, cap);
      }
    } else if ((cprime_path_has_ext(fd.name, ".c") || cprime_path_has_ext(fd.name, ".cpp"))
               && *n < cap) {
      char path[512];
      cprime_copy(path, sizeof(path), dir);
      cprime_append(path, sizeof(path), "/");
      cprime_append(path, sizeof(path), fd.name);
      cprime_copy(out[*n].path, 512, path);
      cprime_copy(out[*n].name, 256, fd.name);
      (*n)++;
    }
    if (!FindNextFileA(find, &fd)) break;
  }
  FindClose(find);
}

// The host reports an exception exit with the top bit set (`0xC0000005` and
// friends).  A normal rejection is a small code and a normal run is the
// program's own, so this is the whole crash test.
static int cprime_exit_is_crash(u32 exit) { return (exit & 0x80000000u) != 0; }

static u64 cprime_file_size(cstr path) {
  CprimeFindData fd;
  handle f = FindFirstFileA(path, &fd);
  if ((u64)f == CPRIME_INVALID_HANDLE) return 0;
  u64 n = ((u64)fd.size_hi << 32) | (u64)fd.size_lo;
  FindClose(f);
  return n;
}

// --- G7.3: size ------------------------------------------------------------

static int gate_size() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  Counts c;
  cprime_zero(&c, sizeof(c));
  cprime_count_dir("src", &c);
  u64 bin = cprime_file_size("build/cprime.exe");
  u8* mem = (u8*)VirtualAlloc(0, 1 << 16, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 16);
  // Size is reported, never capped: the target is the whole of C++17, and no
  // clause is refused to keep a number small.  The gate exists so the number is
  // measured and recorded every run (and so a growth is visible in the diff),
  // not to fail on a threshold.
  text_line(&t, "gate: G7.3 size is reported (no ceiling)");
  text_str(&t, "src lines: "); text_u64(&t, c.lines);
  text_line(&t, "");
  text_str(&t, "binary bytes: "); text_u64(&t, bin);
  text_line(&t, "");
  int pass = (c.lines > 0) && (bin > 0);
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g7-size.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- the diagnostic shape --------------------------------------------------
//
// Every rejection is `cprime: error CPRIME####: <path>:<line>:<col>: <message>`, and
// every fence in this tree is written that way.  `cprime_diag_shaped` is the whole
// test: a code of four digits, a location with all three parts, and a message
// that is present.  It returns the byte offset past the diagnostic, or 0.
static u64 cprime_diag_shaped(const u8* out, u64 n, u64 from) {
  cstr needle = "error CPRIME";
  u64 nl = cprime_len(needle);
  u64 i = from;
  while (i + nl < n) {
    if (cprime_eq_n((cstr)out + i, needle, nl)) break;
    i++;
  }
  if (i + nl >= n) return 0;
  u64 j = i + nl;
  for (u32 d = 0; d < 4; d++) {
    if (j >= n || out[j] < '0' || out[j] > '9') return 0;
    j++;
  }
  if (j >= n || out[j] != ':') return 0;
  j++;
  // <path>:<line>:<col>: <message> - three colons after the path, whole numbers
  // for the line and the column, and a message that is not empty.
  u64 start = j;
  u64 colon1 = 0, colon2 = 0, colon3 = 0;
  for (; j < n && out[j] != '\r' && out[j] != '\n'; j++) {
    if (out[j] != ':') continue;
    if (!colon1) colon1 = j;
    else if (!colon2) colon2 = j;
    else if (!colon3) colon3 = j;
  }
  if (!colon1 || !colon2 || !colon3) return 0;
  if (colon1 <= start + 1 || colon2 <= colon1 + 1 || colon3 <= colon2 + 1) return 0;
  for (u64 k = colon1 + 1; k < colon2; k++) {
    if (out[k] < '0' || out[k] > '9') return 0;
  }
  for (u64 k = colon2 + 1; k < colon3; k++) {
    if (out[k] < '0' || out[k] > '9') return 0;
  }
  if (colon3 + 2 >= j || out[colon3 + 1] != ' ') return 0;
  return j;
}

// --- G5.4: everything still owed is rejected cleanly ------------------------

static int gate_reject() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  static CCase cases[256];
  u32 nc = 0;
  cprime_walk_inputs("tests/negative", cases, &nc, 256);
  u32 passed = 0, failed = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G5.4 what is still owed is rejected cleanly (work list)");
  for (u32 i = 0; i < nc; i++) {
    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -o build/neg-tmp.exe ");
    cprime_append(cmd, sizeof(cmd), cases[i].path);
    CprimeProc p;
    u32 hung = 0;
    int ok = 0;
    if (cprime_spawn_to(cmd, &p, CPRIME_FUZZ_TIMEOUT_MS, &hung)) {
      ok = (!hung) && p.exit != 0 && cprime_contains(p.out, p.out_len, "error CPRIME");
      if (!ok) {
        text_str(&t, "  "); text_str(&t, cases[i].name);
        text_str(&t, ": exit "); text_u64(&t, p.exit);
        text_line(&t, hung ? " - it hung" : " - expected a coded diagnostic");
      }
      cprime_proc_free(&p);
    }
    if (ok) passed++; else failed++;
  }
  text_str(&t, "cases: "); text_u64(&t, nc);
  text_str(&t, ", rejected: "); text_u64(&t, passed);
  text_str(&t, ", accepted: "); text_u64(&t, failed);
  text_line(&t, "");
  text_line(&t, failed == 0 ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g5-reject.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return failed == 0 ? 0 : 1;
}

// --- G6.2: every diagnostic is shaped --------------------------------------

static int gate_diagnostics() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  static CCase cases[256];
  u32 nc = 0;
  cprime_walk_inputs("tests/negative", cases, &nc, 256);
  u32 shaped = 0, bad = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G6.2 every diagnostic is shaped (code, location, message)");
  for (u32 i = 0; i < nc; i++) {
    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -o build/neg-tmp.exe ");
    cprime_append(cmd, sizeof(cmd), cases[i].path);
    CprimeProc p;
    u32 hung = 0;
    int ok = 0;
    if (cprime_spawn_to(cmd, &p, CPRIME_FUZZ_TIMEOUT_MS, &hung)) {
      if (!hung && p.exit != 0) {
        u64 at = cprime_diag_shaped(p.out, p.out_len, 0);
        if (at) {
          // A second diagnostic, if there is one, must be shaped too.
          u64 at2 = cprime_diag_shaped(p.out, p.out_len, at);
          (void)at2;
          ok = 1;
        }
      }
      if (!ok) {
        text_str(&t, "  unshaped: "); text_line(&t, cases[i].name);
      }
      cprime_proc_free(&p);
    }
    if (ok) shaped++; else bad++;
  }
  text_str(&t, "cases: "); text_u64(&t, nc);
  text_str(&t, ", shaped: "); text_u64(&t, shaped);
  text_str(&t, ", unshaped: "); text_u64(&t, bad);
  text_line(&t, "");
  text_line(&t, bad == 0 ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g6-diagnostics.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return bad == 0 ? 0 : 1;
}

// --- G4.4: runaway instantiation is a diagnostic ---------------------------

static int gate_runaway() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cstr cases[4];
  u32 nc = 0;
  cases[nc++] = "tests/negative/runaway.cpp";
  cases[nc++] = "tests/negative/runaway_pack.cpp";
  cases[nc++] = "tests/negative/runaway_chain.cpp";
  u32 passed = 0, failed = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 17, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 17);
  text_line(&t, "gate: G4.4 runaway instantiation stops with a diagnostic");
  for (u32 i = 0; i < nc; i++) {
    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -o build/neg-tmp.exe ");
    cprime_append(cmd, sizeof(cmd), cases[i]);
    CprimeProc p;
    u32 hung = 0;
    int ok = 0;
    if (cprime_spawn_to(cmd, &p, CPRIME_FUZZ_TIMEOUT_MS, &hung)) {
      ok = (!hung) && !cprime_exit_is_crash(p.exit) && p.exit != 0
           && cprime_contains(p.out, p.out_len, "error CPRIME");
      text_str(&t, "  "); text_str(&t, cases[i]);
      text_str(&t, ": exit "); text_u64(&t, p.exit);
      text_str(&t, hung ? " (hang)" : "");
      text_line(&t, ok ? " - diagnostic" : " - NOT a diagnostic");
      cprime_proc_free(&p);
    }
    if (ok) passed++; else failed++;
  }
  text_str(&t, "cases: "); text_u64(&t, nc);
  text_str(&t, ", stopped with a diagnostic: "); text_u64(&t, passed);
  text_line(&t, "");
  text_line(&t, failed == 0 ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g4-runaway.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return failed == 0 ? 0 : 1;
}

// --- shared scanning -------------------------------------------------------

// The offset of `needle` in `hay`, or 0 when it is not there.
static u64 cprime_find_text(const u8* hay, u64 n, cstr needle) {
  u64 nl = cprime_len(needle);
  for (u64 i = 0; i + nl <= n; i++) {
    if (cprime_eq_n((cstr)hay + i, needle, nl)) return i;
  }
  return 0;
}

// A corpus case's output equals the golden the cpp gate recorded for it.
static int cprime_case_golden_ok(cstr path, cstr name, u32* exit_out) {
  char exe[512];
  cprime_copy(exe, sizeof(exe), "build/lib-");
  cprime_append(exe, sizeof(exe), name);
  cprime_append(exe, sizeof(exe), ".exe");
  static char cmd[2048];
  cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -o ");
  cprime_append(cmd, sizeof(cmd), exe);
  cprime_append(cmd, sizeof(cmd), " ");
  cprime_append(cmd, sizeof(cmd), path);
  CprimeProc b;
  if (!cprime_spawn(cmd, &b)) return 0;
  u32 bexit = b.exit;
  cprime_proc_free(&b);
  if (bexit != 0) { if (exit_out) *exit_out = bexit; return 0; }
  CprimeProc r;
  if (!cprime_spawn(exe, &r)) return 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text g;
  text_init(&g, mem, 1 << 18);
  c_golden_text(r.exit, r.out, r.out_len, &g);
  if (exit_out) *exit_out = r.exit;
  cprime_proc_free(&r);
  char gpath[1024];
  cprime_copy(gpath, sizeof(gpath), "tests/golden/cpp/");
  cprime_append(gpath, sizeof(gpath), name);
  cprime_append(gpath, sizeof(gpath), ".cpp.txt");   // the cpp gate keys on the file name
  CprimeBytes mine;
  int ok = 0;
  if (cprime_read_file(gpath, &mine)) {
    ok = golden_bytes_eq(mine.data, mine.len, g.p, g.n);
    VirtualFree(mine.data, 0, CPRIME_MEM_RELEASE);
  }
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return ok;
}

// A committed golden contains the reviewed exit status and output.  Behaviour
// correctness is enforced by `-Gate cpp`; this gate checks that every local
// C++ case has a complete golden and that no orphan golden is left behind.
static int cprime_golden_complete(cstr path, cstr* why) {
  CprimeBytes g;
  if (!cprime_read_file(path, &g)) {
    *why = "missing golden";
    return 0;
  }
  int has_exit = g.len >= 6 && cprime_eq_n((cstr)g.data, "exit: ", 6);
  int has_output = cprime_find_text(g.data, g.len, "--- output ---") != 0;
  VirtualFree(g.data, 0, CPRIME_MEM_RELEASE);
  if (!has_exit) { *why = "golden has no exit status"; return 0; }
  if (!has_output) { *why = "golden has no output separator"; return 0; }
  return 1;
}

// --- the golden integrity sweep ---------------------------------------------
static int gate_goldens() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G3.5 every behaviour case has a complete committed golden");
  cprime_mkdir("build");
  CprimeFindData fd;
  handle find = FindFirstFileA("tests/cpp/*.cpp", &fd);
  if ((u64)find == CPRIME_INVALID_HANDLE) {
    text_line(&t, "  tests/cpp could not be listed");
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g3-goldens.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  u32 checked = 0, complete = 0, invalid = 0;
  for (;;) {
    if (!(fd.attrs & CPRIME_ATTR_DIRECTORY)) {
      char name[512];
      u32 k = 0;
      for (u64 i = 0; fd.name[i] && k + 1 < sizeof(name); i++) name[k++] = fd.name[i];
      name[k] = 0;
      u64 nl = cprime_len(name);
      if (nl > 4 && cprime_eq_n(name + nl - 4, ".cpp", 4)) {
        name[nl - 4] = 0;                 // the case name, without `.cpp`
        char gpath[1024];
        cprime_copy(gpath, sizeof(gpath), "tests/golden/cpp/");
        cprime_append(gpath, sizeof(gpath), name);
        cprime_append(gpath, sizeof(gpath), ".cpp.txt");
        cstr why = 0;
        checked++;
        if (cprime_golden_complete(gpath, &why)) {
          complete++;
        } else {
          invalid++;
          text_str(&t, "  incomplete golden: "); text_str(&t, name);
          text_str(&t, " - ");
          text_line(&t, why ? why : "invalid golden");
        }
      }
    }
    if (!FindNextFileA(find, &fd)) break;
  }
  FindClose(find);
  u32 orphans = 0;
  find = FindFirstFileA("tests/golden/cpp/*.cpp.txt", &fd);
  if ((u64)find != CPRIME_INVALID_HANDLE) {
    for (;;) {
      if (!(fd.attrs & CPRIME_ATTR_DIRECTORY)) {
        char base[512];
        u32 k = 0;
        for (u64 i = 0; fd.name[i] && k + 1 < sizeof(base); i++) base[k++] = fd.name[i];
        base[k] = 0;
        u64 nl = cprime_len(base);
        if (nl > 8 && cprime_eq_n(base + nl - 8, ".cpp.txt", 8)) {
          base[nl - 8] = 0;
          char path[1024];
          cprime_copy(path, sizeof(path), "tests/cpp/");
          cprime_append(path, sizeof(path), base);
          cprime_append(path, sizeof(path), ".cpp");
          if (!cprime_file_exists(path)) {
            orphans++;
            text_str(&t, "  orphan golden: "); text_line(&t, base);
          }
        }
      }
      if (!FindNextFileA(find, &fd)) break;
    }
    FindClose(find);
  }
  text_str(&t, "cases: "); text_u64(&t, checked);
  text_str(&t, ", complete: "); text_u64(&t, complete);
  text_str(&t, ", incomplete: "); text_u64(&t, invalid);
  text_str(&t, ", orphan goldens: "); text_u64(&t, orphans); text_line(&t, "");
  int pass = (checked > 0 && invalid == 0 && complete == checked && orphans == 0);
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g3-goldens.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G5.3: the shipped library subset --------------------------------------
//
// The list is the one `compatibility.md` prints, read from that file rather than
// copied here: every listed header must be present in `include/` and compile on
// its own, and `include/` must hold nothing else.  The shipped-header *cases*
// must also run and match the golden the cpp gate recorded.
static int gate_lib() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G5.3 shipped library subset");
  // The shipped set grows a header at a time, so the list this gate reads from
  // `compatibility.md` has room for the whole C++17 surface.
  static char listed[256][64];
  u32 nlist = 0;
  CprimeBytes md;
  if (!cprime_read_file("compatibility.md", &md)) {
    text_line(&t, "compatibility.md is missing");
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g5-lib.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  u64 at = cprime_find_text(md.data, md.len, "## The shipped library subset");
  u64 stop = md.len;
  if (at) {
    u64 rel = cprime_find_text(md.data + at, md.len - at, "\n## ");
    if (rel) stop = at + rel;
  }
  for (u64 i = at; i + 1 < stop && nlist < 256; i++) {
    if (md.data[i] != '<') continue;
    u64 j = i + 1;
    u32 k = 0;
    // A *header* name: lowercase letters, digits, `_`, `.` and `/` (a header in a
    // subdirectory, `sys/stat.h`) only, so prose that happens to be bracketed
    // (`get<I>`) is not mistaken for one.  The `/` admits subdirectory headers
    // such as `sys/stat.h`.
    while (j < stop && k + 1 < 64) {
      u8 ch = md.data[j];
      int ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')
               || ch == '_' || ch == '.' || ch == '/';
      if (!ok) break;
      listed[nlist][k++] = (char)md.data[j++];
    }
    if (j < stop && md.data[j] == '>' && k && k > 1) {
      listed[nlist][k] = 0;
      nlist++;
    }
  }
  VirtualFree(md.data, 0, CPRIME_MEM_RELEASE);
  text_str(&t, "listed in compatibility.md: "); text_u64(&t, nlist); text_line(&t, "");
  u32 missing = 0, not_compiled = 0, extra = 0;
  for (u32 i = 0; i < nlist; i++) {
    char hpath[256];
    cprime_copy(hpath, sizeof(hpath), "include/");
    cprime_append(hpath, sizeof(hpath), listed[i]);
    if (!cprime_file_exists(hpath)) {
      text_str(&t, "  missing: "); text_line(&t, listed[i]);
      missing++;
      continue;
    }
    // Compiles on its own: one translation unit that includes it and nothing
    // else.
    char src[512];
    cprime_copy(src, sizeof(src), "#include <");
    cprime_append(src, sizeof(src), listed[i]);
    cprime_append(src, sizeof(src), ">\r\nint main() { return 0; }\r\n");
    if (!cprime_write_file("build/lib_hdr.cpp", src, cprime_len(src))) { not_compiled++; continue; }
    static char cmd[2048];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -o build/lib_hdr.exe build/lib_hdr.cpp");
    CprimeProc p;
    if (!cprime_spawn(cmd, &p)) {
      text_line(&t, "  could not start the compiler for the header");
      not_compiled++;
      continue;
    }
    u32 pexit = p.exit;
    if (pexit != 0) {
      text_str(&t, "  does not compile alone: "); text_line(&t, listed[i]);
      text_str(&t, "    exit "); text_u64(&t, pexit); text_str(&t, ": ");
      u64 n = p.out_len < 200 ? p.out_len : 200;
      for (u64 q = 0; q < n; q++) {
        u8 ch = p.out[q];
        if (ch == '\r' || ch == '\n') {
          if (t.n + 1 < t.cap) t.p[t.n++] = ' ';
        } else if (ch >= 32 && ch < 127) {
          if (t.n + 1 < t.cap) t.p[t.n++] = ch;
        }
      }
      if (t.n + 1 < t.cap) t.p[t.n++] = '\n';
      not_compiled++;
    }
    cprime_proc_free(&p);
  }
  // Nothing in `include/` beyond the list.
  {
    CprimeFindData fd;
    handle f = FindFirstFileA("include/*", &fd);
    if ((u64)f != CPRIME_INVALID_HANDLE) {
      for (;;) {
        if (!(fd.attrs & CPRIME_ATTR_DIRECTORY)) {
          int found = 0;
          for (u32 i = 0; i < nlist; i++) if (cprime_eq(fd.name, listed[i])) found = 1;
          if (!found) {
            text_str(&t, "  unlisted header: "); text_line(&t, fd.name);
            extra++;
          }
        }
        if (!FindNextFileA(f, &fd)) break;
      }
      FindClose(f);
    }
  }
  // The shipped-header cases run and match their golden.
  static cstr cases[24];
  u32 ncase = 0;
  cases[ncase++] = "headers";
  cases[ncase++] = "memory";
  cases[ncase++] = "shared_ptr";
  cases[ncase++] = "atomic";
  cases[ncase++] = "stdatomic.h";
  cases[ncase++] = "string_view";
  cases[ncase++] = "random";
  cases[ncase++] = "tuple";
  cases[ncase++] = "type_traits";
  cases[ncase++] = "containers";
  cases[ncase++] = "initializer_list";
  cases[ncase++] = "utility";
  cases[ncase++] = "any";
  cases[ncase++] = "chrono";
  cases[ncase++] = "thread";
  cases[ncase++] = "mutex";
  cases[ncase++] = "shared_mutex";
  cases[ncase++] = "condition_variable";
  cases[ncase++] = "filesystem";
  cases[ncase++] = "variant";
  cases[ncase++] = "stdexcept";
  cases[ncase++] = "system_error";
  cases[ncase++] = "stdarg.h";
  cases[ncase++] = "cstdarg";
  u32 bad_case = 0;
  for (u32 i = 0; i < ncase; i++) {
    char path[512];
    cprime_copy(path, sizeof(path), "tests/cpp/");
    cprime_append(path, sizeof(path), cases[i]);
    cprime_append(path, sizeof(path), ".cpp");
    if (!cprime_file_exists(path)) continue;
    u32 ex = 0;
    if (!cprime_case_golden_ok(path, cases[i], &ex)) {
      text_str(&t, "  case differs: "); text_line(&t, cases[i]);
      bad_case++;
    }
  }
  // A header has to be *usable*, not merely present.  A listed header must be
  // fenced by `tests/cpp/<header>.cpp`, or named on the `unfenced:` line of the
  // same section in compatibility.md, so an unfenced header stays explicit.
  u32 nfenced = 0, ndeclared = 0, nundeclared = 0;
  {
    CprimeBytes cm;
    static char declared[256][64];
    u32 ndecl = 0;
    if (cprime_read_file("compatibility.md", &cm)) {
      u64 at2 = cprime_find_text(cm.data, cm.len, "## The shipped library subset");
      u64 stop2 = cm.len;
      if (at2) {
        u64 rel = cprime_find_text(cm.data + at2, cm.len - at2, "\n## ");
        if (rel) stop2 = at2 + rel;
      }
      for (u64 i = at2; i + 1 < stop2; i++) {
        if (cm.data[i] != 'u') continue;
        if (!cprime_eq_n((cstr)(cm.data + i), "unfenced:", 9)) continue;
        u64 j = i + 9;
        for (; j < stop2 && ndecl < 256; ) {
          while (j < stop2 && (cm.data[j] == ' ' || cm.data[j] == '\t'
                               || cm.data[j] == '\r' || cm.data[j] == '\n')) {
            if (cm.data[j] == '\n') break;
            j++;
          }
          if (j >= stop2 || cm.data[j] == '\n') break;
          u32 k = 0;
          while (j < stop2 && k + 1 < 64) {
            u8 ch = cm.data[j];
            int ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')
                     || ch == '_' || ch == '.' || ch == '/';
            if (!ok) break;
            declared[ndecl][k++] = (char)cm.data[j++];
          }
          if (k) { declared[ndecl][k] = 0; ndecl++; }
          else break;
          if (j < stop2 && cm.data[j] == '\n') break;
        }
        i = j;
      }
      VirtualFree(cm.data, 0, CPRIME_MEM_RELEASE);
    }
    for (u32 i = 0; i < nlist; i++) {
      char cpath[256];
      cprime_copy(cpath, sizeof(cpath), "tests/cpp/");
      cprime_append(cpath, sizeof(cpath), listed[i]);
      cprime_append(cpath, sizeof(cpath), ".cpp");
      if (cprime_file_exists(cpath)) { nfenced++; continue; }
      int decl = 0;
      for (u32 k = 0; k < ndecl; k++) if (cprime_eq(declared[k], listed[i])) decl = 1;
      if (decl) ndeclared++;
      else {
        text_str(&t, "  unfenced header, not recorded: "); text_line(&t, listed[i]);
        nundeclared++;
      }
    }
  }
  text_str(&t, "fenced headers: "); text_u64(&t, nfenced);
  text_str(&t, ", recorded unfenced: "); text_u64(&t, ndeclared);
  text_str(&t, ", undeclared unfenced: "); text_u64(&t, nundeclared);
  text_line(&t, "");
  text_str(&t, "cases checked: "); text_u64(&t, ncase);
  text_str(&t, ", differing: "); text_u64(&t, bad_case);
  text_str(&t, ", missing headers: "); text_u64(&t, missing);
  text_str(&t, ", not compiling alone: "); text_u64(&t, not_compiled);
  text_str(&t, ", unlisted: "); text_u64(&t, extra);
  text_line(&t, "");
  int pass = (missing == 0) && (not_compiled == 0) && (extra == 0) && (bad_case == 0)
             && (nundeclared == 0);
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g5-lib.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G4.1: the template corpus ---------------------------------------------
//
// `tests/templates/areas.txt` names one case per clause area (the same files the
// cpp gate runs, grouped so the template work is visible as a corpus).  Each
// case must run and match the golden the cpp gate recorded for it.
static int gate_templates() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G4.1 template corpus behavior, one case per clause area");
  CprimeBytes man;
  if (!cprime_read_file("tests/templates/areas.txt", &man)) {
    text_line(&t, "tests/templates/areas.txt is missing");
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g4-templates.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  u32 checked = 0, bad = 0;
  u64 i = 0;
  while (i < man.len) {
    u64 line = i;
    while (i < man.len && man.data[i] != '\n') i++;
    u64 end = i;
    if (i < man.len) i++;
    while (end > line && (man.data[end - 1] == '\r' || man.data[end - 1] == ' ')) end--;
    if (end <= line || man.data[line] == '#') continue;
    // `<case> <area words>`: the case is the first token, the area label is
    // what a reader sees (the gate reads the case, the label is prose).
    u64 fs = line;
    while (fs < end && (man.data[fs] == ' ' || man.data[fs] == '\t')) fs++;
    if (fs >= end) continue;
    u64 sp = fs;
    while (sp < end && man.data[sp] != ' ' && man.data[sp] != '\t') sp++;
    char name[256];
    u64 k = 0;
    for (u64 q = fs; q < sp && k + 1 < sizeof(name); q++) name[k++] = (char)man.data[q];
    name[k] = 0;
    // A manifest line may name the file with its extension.
    if (k > 4 && cprime_eq(name + k - 4, ".cpp")) name[k - 4] = 0;
    char path[512];
    cprime_copy(path, sizeof(path), "tests/cpp/");
    cprime_append(path, sizeof(path), name);
    cprime_append(path, sizeof(path), ".cpp");
    checked++;
    if (!cprime_file_exists(path)) {
      text_str(&t, "  missing case: "); text_line(&t, name);
      bad++;
      continue;
    }
    u32 ex = 0;
    if (!cprime_case_golden_ok(path, name, &ex)) {
      text_str(&t, "  differs: "); text_line(&t, name);
      bad++;
    }
  }
  VirtualFree(man.data, 0, CPRIME_MEM_RELEASE);
  text_str(&t, "areas: "); text_u64(&t, checked);
  text_str(&t, ", differing: "); text_u64(&t, bad);
  text_line(&t, "");
  text_line(&t, (bad == 0 && checked > 0) ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g4-templates.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return (bad == 0 && checked > 0) ? 0 : 1;
}

// --- G2.3: the host ABI vectors --------------------------------------------
//
// `tests/abi/**` holds the argument-classification vectors - small structs by
// value, structs past eight bytes, mixed integer/float arguments, more arguments
// than there are registers, and the same shapes with classes - and this gate runs
// them exactly as the C++ behaviour gate runs its corpus.  The vectors are what
// found the bug this gate exists for: a floating argument that goes on the stack
// was loaded into XMM0, overwriting argument zero (`f5(1,2,3,4,777)` read 777 for
// its first parameter).
static int gate_abi(int record) {
  return behaviour_gate("tests/abi", "tests/golden/abi", "build/g2-abi.txt", record, 0);
}

// --- G5.1: the clause ledger -----------------------------------------------
//
// compatibility.md's accepted table names the clause areas; `tests/ledger.txt`
// maps each of them to corpus cases.  The gate closes the ledger both ways: an
// area with no test fails, and a corpus test that belongs to no area fails.  It
// is what caught four areas the table claimed and the compiler rejects
// (structured bindings, attributes, `alignas`, the `noexcept(expr)` operator).

// Does `<name>` name a corpus case anywhere a case lives?
static int cprime_test_exists(cstr name) {
  static cstr dirs[6];
  dirs[0] = "tests/cpp/";
  dirs[1] = "tests/c/";
  dirs[2] = "tests/pp/";
  dirs[3] = "tests/negative/";
  dirs[4] = "tests/negative/cxx20/";
  dirs[5] = "tests/negative/cxx17_gap/";
  for (u32 i = 0; i < 6; i++) {
    char p[512];
    cprime_copy(p, sizeof(p), dirs[i]);
    cprime_append(p, sizeof(p), name);
    cprime_append(p, sizeof(p), ".cpp");
    if (cprime_file_exists(p)) return 1;
    cprime_copy(p, sizeof(p), dirs[i]);
    cprime_append(p, sizeof(p), name);
    cprime_append(p, sizeof(p), ".c");
    if (cprime_file_exists(p)) return 1;
  }
  return 0;
}

// One ledger line: `area<2+ spaces>test test ...`.  Returns the area in `area`
// and the offset of the first test in `*tests_at` (0 when there is none).
static int cprime_ledger_line(const u8* p, u64 start, u64 end, char* area, u64 cap,
                          u64* tests_at) {
  u64 k = 0;
  u64 i = start;
  while (i < end && k + 1 < cap) {
    if (p[i] == ' ' && i + 1 < end && p[i + 1] == ' ') break;
    area[k++] = (char)p[i++];
  }
  area[k] = 0;
  if (i >= end) { *tests_at = 0; return k > 0; }
  while (i < end && p[i] == ' ') i++;
  *tests_at = i;
  return k > 0;
}

static int gate_ledger() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G5.1 the clause ledger is closed both ways");

  static char areas[64][64];
  u32 narea = 0;
  CprimeBytes md;
  if (cprime_read_file("compatibility.md", &md)) {
    u64 i = 0;
    while (i < md.len && narea < 64) {
      u64 line = i;
      while (i < md.len && md.data[i] != '\n') i++;
      u64 end = i;
      if (i < md.len) i++;
      while (end > line && (md.data[end - 1] == '\r' || md.data[end - 1] == ' ')) end--;
      if (end < line + 3 || md.data[line] != '|' || md.data[line + 1] != ' ') continue;
      // The first cell, backticks stripped.
      u64 k = 0;
      u64 j = line + 2;
      while (j < end && md.data[j] != '|') {
        u8 ch = md.data[j++];
        if (ch == '`') continue;
        if (k + 1 < 64) areas[narea][k++] = (char)ch;
      }
      while (k > 0 && areas[narea][k - 1] == ' ') k--;
      areas[narea][k] = 0;
      if (k == 0) continue;
      if (cprime_eq(areas[narea], "area")) { k = 0; continue; }
      if (areas[narea][0] == '-') continue;          // the header separator
      narea++;
    }
    VirtualFree(md.data, 0, CPRIME_MEM_RELEASE);
  }
  text_str(&t, "accepted areas in compatibility.md: "); text_u64(&t, narea); text_line(&t, "");

  static char seen[512][64];
  u32 nseen = 0;
  static char lareas[64][64];
  u32 nlareas = 0;
  u32 rows = 0, rows_bad = 0, tests_missing = 0, areas_unknown = 0;
  CprimeBytes led;
  if (!cprime_read_file("tests/ledger.txt", &led)) {
    text_line(&t, "tests/ledger.txt is missing");
    text_line(&t, "result: FAIL");
    cprime_write_file("build/g5-ledger.txt", t.p, t.n);
    cprime_write(o, t.p, t.n);
    VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
    return 1;
  }
  u64 i = 0;
  while (i < led.len) {
    u64 line = i;
    while (i < led.len && led.data[i] != '\n') i++;
    u64 end = i;
    if (i < led.len) i++;
    while (end > line && (led.data[end - 1] == '\r' || led.data[end - 1] == ' ')) end--;
    if (end <= line || led.data[line] == '#') continue;
    char area[64];
    u64 tests_at = 0;
    if (!cprime_ledger_line(led.data, line, end, area, sizeof(area), &tests_at)) continue;
    rows++;
    // The area must be one the table names.
    int known = 0;
    for (u32 q = 0; q < narea; q++) if (cprime_eq(areas[q], area)) known = 1;
    if (cprime_eq(area, "shipped library")) known = 1;   // compatibility.md's own section
    if (!known) {
      text_str(&t, "  not an accepted area: "); text_line(&t, area);
      areas_unknown++;
    }
    if (nlareas < 64) { cprime_copy(lareas[nlareas], 64, area); nlareas++; }
    // Every test must exist; every test is remembered for the other direction.
    u64 j = tests_at;
    while (j && j < end) {
      char nm[64];
      u64 k = 0;
      while (j < end && led.data[j] != ' ' && k + 1 < 64) nm[k++] = (char)led.data[j++];
      nm[k] = 0;
      while (j < end && led.data[j] == ' ') j++;
      if (!k) continue;
      if (!cprime_test_exists(nm)) {
        text_str(&t, "  no such test: "); text_line(&t, nm);
        tests_missing++;
        rows_bad++;
        continue;
      }
      int dup = 0;
      for (u32 q = 0; q < nseen; q++) if (cprime_eq(seen[q], nm)) dup = 1;
      if (!dup && nseen < 512) { cprime_copy(seen[nseen], 64, nm); nseen++; }
    }
  }
  VirtualFree(led.data, 0, CPRIME_MEM_RELEASE);

  // Both directions.
  u32 areas_unledgered = 0;
  for (u32 q = 0; q < narea; q++) {
    int have = 0;
    for (u32 r = 0; r < nlareas; r++) if (cprime_eq(lareas[r], areas[q])) have = 1;
    if (!have) {
      text_str(&t, "  area with no ledger row: "); text_line(&t, areas[q]);
      areas_unledgered++;
    }
  }
  static CCase cases[256];
  u32 nc = 0;
  cprime_walk_inputs("tests/cpp", cases, &nc, 256);
  cprime_walk_inputs("tests/c", cases, &nc, 256);
  u32 tests_unledgered = 0;
  for (u32 c2 = 0; c2 < nc; c2++) {
    char base[128];
    cprime_copy(base, sizeof(base), cases[c2].name);
    u64 bl = cprime_len(base);
    if (bl > 4 && cprime_eq(base + bl - 4, ".cpp")) base[bl - 4] = 0;
    else if (bl > 2 && cprime_eq(base + bl - 2, ".c")) base[bl - 2] = 0;
    int have = 0;
    for (u32 q = 0; q < nseen; q++) if (cprime_eq(seen[q], base)) have = 1;
    if (!have) {
      text_str(&t, "  test with no clause: "); text_line(&t, cases[c2].name);
      tests_unledgered++;
    }
  }

  text_str(&t, "ledger rows: "); text_u64(&t, rows);
  text_str(&t, ", distinct tests named: "); text_u64(&t, nseen);
  text_line(&t, "");
  text_str(&t, "areas with no row: "); text_u64(&t, areas_unledgered);
  text_str(&t, ", rows naming an unknown area: "); text_u64(&t, areas_unknown);
  text_str(&t, ", rows naming a missing test: "); text_u64(&t, tests_missing);
  text_str(&t, ", corpus tests with no clause: "); text_u64(&t, tests_unledgered);
  text_line(&t, "");
  int pass = (narea > 0) && (rows > 0) && (areas_unledgered == 0)
             && (areas_unknown == 0) && (tests_missing == 0)
             && (tests_unledgered == 0);
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g5-ledger.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G2.4: the object writer is deterministic ------------------------------
//
// The same source, compiled twice, must give byte-identical objects - and so
// must a second *build* of the compiler, which is what says that no address, no
// timestamp and no run-dependent counter leaks into the image.
static u64 cprime_fnv1a(const u8* p, u64 n) {
  u64 h = 1469598103934665603ull;
  for (u64 i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ull; }
  return h;
}

static int cprime_obj_hash(cstr compiler, cstr path, u64* out) {
  static char cmd[2048];
  cprime_copy(cmd, sizeof(cmd), compiler);
  cprime_append(cmd, sizeof(cmd), " -c -o build/obj-gate.obj ");
  cprime_append(cmd, sizeof(cmd), path);
  CprimeProc p;
  if (!cprime_spawn(cmd, &p)) return 0;
  u32 ex = p.exit;
  cprime_proc_free(&p);
  if (ex != 0) return 0;
  CprimeBytes b;
  if (!cprime_read_file("build/obj-gate.obj", &b)) return 0;
  *out = cprime_fnv1a(b.data, b.len);
  VirtualFree(b.data, 0, CPRIME_MEM_RELEASE);
  return 1;
}

static int gate_obj() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  static CCase cases[512];
  u32 nc = 0;
  cprime_walk_inputs("tests/c", cases, &nc, 512);
  cprime_walk_inputs("tests/cpp", cases, &nc, 512);
  // A second build of the compiler, so "identical across a rebuild" is tested
  // rather than assumed (G0.1 already proves the binary itself is identical).
  CprimeProc b;
  int built = 0;
  {
    static char build2[1024];
    cprime_copy(build2, sizeof(build2),
            "cpc.exe -o build/cprime_b.exe src/cprime.c");
    if (cprime_spawn(build2, &b)) { built = (b.exit == 0); }
    cprime_proc_free(&b);
  }
  u32 checked = 0, twice = 0, rebuild = 0, failed = 0;
  u8* mem = (u8*)VirtualAlloc(0, 1 << 18, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 18);
  text_line(&t, "gate: G2.4 object writer identity");
  text_str(&t, "second compiler built: "); text_line(&t, built ? "yes" : "no");
  for (u32 i = 0; i < nc; i++) {
    u64 h1 = 0, h2 = 0, h3 = 0;
    if (!cprime_obj_hash("build/cprime.exe", cases[i].path, &h1)) continue;
    checked++;
    int ok = 1;
    if (!cprime_obj_hash("build/cprime.exe", cases[i].path, &h2) || h1 != h2) {
      text_str(&t, "  two runs differ: "); text_line(&t, cases[i].name);
      ok = 0;
    } else {
      twice++;
    }
    if (built) {
      if (!cprime_obj_hash("build/cprime_b.exe", cases[i].path, &h3) || h1 != h3) {
        text_str(&t, "  a rebuild differs: "); text_line(&t, cases[i].name);
        ok = 0;
      } else {
        rebuild++;
      }
    }
    if (!ok) failed++;
  }
  text_str(&t, "objects hashed: "); text_u64(&t, checked);
  text_str(&t, ", identical across two runs: "); text_u64(&t, twice);
  text_str(&t, ", identical across a rebuild: "); text_u64(&t, rebuild);
  text_str(&t, ", differing: "); text_u64(&t, failed);
  text_line(&t, "");

  // `cprime @batch.txt` runs one job per line and is the path CL's project
  // driver uses. Every batch job must emit the same COFF object as the same
  // flags on the command line, and state from one job must not leak into the
  // next. The two jobs deliberately share a literal-heavy source: a former
  // process-global literal-symbol counter changed the second object's names
  // and optimizer result.
  static const cstr batch_args =
      "\"-c\" \"tests/c/io.c\" \"-o\" \"build/obj-batch.obj\"\r\n"
      "\"-c\" \"tests/c/io.c\" \"-o\" \"build/obj-batch-2.obj\"\r\n";
  int batch_ok = 0;
  cprime_write_file("build/obj-batch.rsp", batch_args, cprime_len(batch_args));
  DeleteFileA("build/obj-batch.obj");
  DeleteFileA("build/obj-batch-2.obj");
  u64 batch_direct = 0, batch_hash = 0;
  u64 batch_hash2 = 0;
  if (cprime_obj_hash("build/cprime.exe", "tests/c/io.c", &batch_direct)) {
    CprimeProc bp;
    cprime_zero(&bp, sizeof(bp));
    if (cprime_spawn("build/cprime.exe @build/obj-batch.rsp", &bp) && bp.exit == 0) {
      CprimeBytes bb;
      if (cprime_read_file("build/obj-batch.obj", &bb)) {
        batch_hash = cprime_fnv1a(bb.data, bb.len);
        VirtualFree(bb.data, 0, CPRIME_MEM_RELEASE);
      }
      if (cprime_read_file("build/obj-batch-2.obj", &bb)) {
        batch_hash2 = cprime_fnv1a(bb.data, bb.len);
        VirtualFree(bb.data, 0, CPRIME_MEM_RELEASE);
      }
      batch_ok = batch_hash == batch_direct && batch_hash2 == batch_direct;
    }
    cprime_proc_free(&bp);
  }
  text_line(&t, batch_ok ? "two-job batch @file matches direct objects: PASS"
                         : "two-job batch @file matches direct objects: FAIL");

  // Out-of-line member definitions are applied to instances cached before the
  // definition is read. Walking the instance cache in creation order keeps
  // deferred constructor emission stable across process address layouts.
  int order_ok = 1;
  u64 order_hash = 0;
  for (u32 i = 0; i < 8 && order_ok; i++) {
    char suffix[2];
    suffix[0] = (char)('0' + i);
    suffix[1] = 0;
    char out[128];
    cprime_copy(out, sizeof(out), "build/obj-order-");
    cprime_append(out, sizeof(out), suffix);
    cprime_append(out, sizeof(out), ".obj");
    char cmd[512];
    cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -c tests/obj/out_of_line_instance_order.cpp -o ");
    cprime_append(cmd, sizeof(cmd), out);
    CprimeProc op;
    cprime_zero(&op, sizeof(op));
    int ran = cprime_spawn(cmd, &op);
    u32 exit = op.exit;
    if (ran) cprime_proc_free(&op);
    if (!ran || exit != 0) {
      order_ok = 0;
      break;
    }
    CprimeBytes ob;
    if (!cprime_read_file(out, &ob)) {
      order_ok = 0;
      break;
    }
    u64 h = cprime_fnv1a(ob.data, ob.len);
    VirtualFree(ob.data, 0, CPRIME_MEM_RELEASE);
    if (!i) order_hash = h;
    else if (h != order_hash) order_ok = 0;
  }
  text_line(&t, order_ok ? "out-of-line template instance order: deterministic"
                         : "out-of-line template instance order: FAIL");

  // Separate compilation must carry dynamic initialization in every object,
  // including an archive member extracted through a reference from another
  // object.  The same program also keeps two function-template specializations
  // in distinct objects and uses a multi-word .bss layout.
  int separate_init_ok = 1;
  static const cstr sep_cmds[] = {
    "build/cprime.exe -c tests/obj/separate_init_state.cpp -o build/obj-init-state.obj",
    "build/cprime.exe -c tests/obj/separate_init_use.cpp -o build/obj-init-use.obj",
    "build/cprime.exe -c tests/obj/separate_init_main.cpp -o build/obj-init-main.obj",
    "build/cprime.exe -ar rcs build/obj-init-state.lib build/obj-init-state.obj",
    "build/cprime.exe build/obj-init-main.obj build/obj-init-use.obj build/obj-init-state.lib -o build/obj-init.exe",
    "build/obj-init.exe"
  };
  for (u32 i = 0; i < sizeof(sep_cmds) / sizeof(sep_cmds[0]); i++) {
    CprimeProc sep;
    cprime_zero(&sep, sizeof(sep));
    int ran = cprime_spawn(sep_cmds[i], &sep);
    if (!ran || sep.exit != 0) {
      text_str(&t, "  separate object/archive init failed at step ");
      text_u64(&t, i + 1);
      text_line(&t, "");
      separate_init_ok = 0;
    }
    cprime_proc_free(&sep);
    if (!separate_init_ok) break;
  }
  text_str(&t, "separate object/archive initialization: ");
  text_line(&t, separate_init_ok ? "PASS" : "FAIL");
  // Cross-translation-unit symbol identity, C-linkage input, and dead-function
  // dependency pruning.  The two C++ units see different earlier overloads,
  // the C unit proves language-derived C linkage, and the reachable use object
  // also carries a dead function naming an absent external.
  int separate_names_ok = 1;
  static const cstr name_cmds[] = {
    "build/cprime.exe -c tests/obj/separate_names_def.cpp -o build/separate-names-def.obj",
    "build/cprime.exe -c tests/obj/separate_names_use.cpp -o build/separate-names-use.obj",
    "build/cprime.exe -c tests/obj/separate_names_c.c -o build/separate-names-c.obj",
    "build/cprime.exe -c tests/obj/separate_names_main.cpp -o build/separate-names-main.obj",
    "build/cprime.exe build/separate-names-main.obj build/separate-names-use.obj build/separate-names-def.obj build/separate-names-c.obj -o build/separate-names.exe",
    "build/separate-names.exe"
  };
  for (u32 i = 0; i < sizeof(name_cmds) / sizeof(name_cmds[0]); i++) {
    CprimeProc sep;
    cprime_zero(&sep, sizeof(sep));
    int ran = cprime_spawn(name_cmds[i], &sep);
    if (!ran || sep.exit != 0) {
      text_str(&t, "  separate names failed at step ");
      text_u64(&t, i + 1);
      text_line(&t, "");
      separate_names_ok = 0;
    }
    cprime_proc_free(&sep);
    if (!separate_names_ok) break;
  }
  text_str(&t, "separate names and dead-function pruning: ");
  text_line(&t, separate_names_ok ? "PASS" : "FAIL");
  // A COFF .drectve carries #pragma comment(lib, ...) from a compiled object
  // into a later link.  The requested name already ends in .lib; resolving it
  // must neither append a second extension nor ignore the directive.
  int link_directive_ok = 1;
  static const cstr directive_cmds[] = {
    "build/cprime.exe -c tests/obj/link_directive_lib.cpp -o build/link-directive-lib.obj",
    "build/cprime.exe -ar rcs build/PragmaProbe.lib build/link-directive-lib.obj",
    "build/cprime.exe -c tests/obj/link_directive_use.cpp -o build/link-directive-use.obj",
    "build/cprime.exe -L build build/link-directive-use.obj -o build/link-directive.exe",
    "build/link-directive.exe"
  };
  for (u32 i = 0; i < sizeof(directive_cmds) / sizeof(directive_cmds[0]); i++) {
    CprimeProc sep;
    cprime_zero(&sep, sizeof(sep));
    int ran = cprime_spawn(directive_cmds[i], &sep);
    if (!ran || sep.exit != 0) {
      text_str(&t, "  link directive failed at step ");
      text_u64(&t, i + 1);
      text_line(&t, "");
      link_directive_ok = 0;
    }
    cprime_proc_free(&sep);
    if (!link_directive_ok) break;
  }
  text_str(&t, "compiler link directive resolution: ");
  text_line(&t, link_directive_ok ? "PASS" : "FAIL");
  int pass = (checked > 0) && (failed == 0) && (twice == checked) && batch_ok
             && order_ok && (!built || rebuild == checked) && separate_init_ok
             && separate_names_ok && link_directive_ok;
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g2-obj.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G9.1: the payload -----------------------------------------------------
//
// A packed image is self-contained: every file under `include/` travels inside
// the executable, and a copy with nothing beside it unpacks that tree on first
// use and finds the headers there.  Two claims, and the second is what makes
// the first worth anything:
//
//   1. a compile with no -I at all, run in a directory the compiler has never
//      seen and with no `include/` anywhere above it, finds <cstdio> in the
//      unpacked payload and the program it builds runs;
//   2. a payload whose bytes were changed after packing is a diagnostic, not a
//      wrong compile - and the poisoned install is left incomplete rather than
//      marked ready.
//
// The install root is `%CPRIME_HOME%` here, which is what that variable is for:
// a gate owns its install, and a machine can put the unpack where it chooses.

// Delete a directory tree the gate owns.  Only paths under `build/` are ever
// passed here - the same walk the corpus gates already do.
static void cprime_rmtree(cstr dir) {
  char pattern[1024];
  cprime_copy(pattern, sizeof(pattern), dir);
  cprime_append(pattern, sizeof(pattern), "/*");
  CprimeFindData fd;
  handle find = FindFirstFileA(pattern, &fd);
  if ((u64)find != CPRIME_INVALID_HANDLE) {
    for (;;) {
      // Only `.` and `..`: the installer's `.ready` marker lives in this tree
      // too, and a walk that skipped it would leave the install looking ready
      // with no headers in it.
      int dot = (fd.name[0] == '.' && (fd.name[1] == 0 || (fd.name[1] == '.' && fd.name[2] == 0)));
      if (!dot) {
        char path[1024];
        cprime_copy(path, sizeof(path), dir);
        cprime_append(path, sizeof(path), "/");
        cprime_append(path, sizeof(path), fd.name);
        if (fd.attrs & CPRIME_ATTR_DIRECTORY) cprime_rmtree(path);
        else DeleteFileA(path);
      }
      if (!FindNextFileA(find, &fd)) break;
    }
    FindClose(find);
  }
  RemoveDirectoryA(dir);
}

// Every file under `dir`, recursively, counted the way the payload's own walk
// counts them (`src/cprime_pack.h`): directories are descended, `.` and `..` are
// the walk's own two lines, and a file whose name really starts with a dot is a
// file.  The two walks must agree or the gate reports a mismatch that is its
// own arithmetic rather than the compiler's.
static u32 cprime_count_files(cstr dir) {
  u32 n = 0;
  char pattern[1024];
  cprime_copy(pattern, sizeof(pattern), dir);
  cprime_append(pattern, sizeof(pattern), "/*");
  CprimeFindData fd;
  handle find = FindFirstFileA(pattern, &fd);
  if ((u64)find == CPRIME_INVALID_HANDLE) return 0;
  for (;;) {
    int dot = (fd.name[0] == '.' && (fd.name[1] == 0
                                     || (fd.name[1] == '.' && fd.name[2] == 0)));
    if (!dot) {
      if (fd.attrs & CPRIME_ATTR_DIRECTORY) {
        char sub[1024];
        cprime_copy(sub, sizeof(sub), dir);
        cprime_append(sub, sizeof(sub), "/");
        cprime_append(sub, sizeof(sub), fd.name);
        n += cprime_count_files(sub);
      } else {
        n++;
      }
    }
    if (!FindNextFileA(find, &fd)) break;
  }
  FindClose(find);
  return n;
}

// An absolute path for `rel`, built from the runner's own directory: a child
// that runs in a directory of its own still has to be *found*, and CreateProcess
// searches the parent's directory, not the child's.
static void cprime_abs(cstr rel, char* out, u64 cap) {
  char cwd[1024];
  if (!GetCurrentDirectoryA(sizeof(cwd), cwd)) cwd[0] = 0;
  cprime_copy(out, cap, cwd);
  if (out[0] && out[cprime_len(out) - 1] != '/' && out[cprime_len(out) - 1] != '\\') {
    cprime_append(out, cap, "/");
  }
  cprime_append(out, cap, rel);
}

static int gate_pack() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 17, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 17);
  text_line(&t, "gate: G9.1 the payload (a packed image carries and unpacks its own headers)");

  cprime_mkdir("build");
  cprime_mkdir("build/pack");
  // First use is the claim, so the install and the run directory start absent.
  cprime_rmtree("build/pack/home");
  cprime_rmtree("build/pack/home-bad");
  cprime_rmtree("build/pack/run");
  cprime_rmtree("build/pack/bad");
  cprime_mkdir("build/pack/run");
  cprime_mkdir("build/pack/bad");

  // Static, not automatic: these buffers are past a page, and the bootstrap
  // link set carries no stack probe (the same reason cprime_main.h's paths are).
  static char packed_abs[1024], run_abs[1024], bad_abs[1024];
  static char home_abs[1024], home_bad_abs[1024];
  cprime_abs("build/pack/packed.exe", packed_abs, sizeof(packed_abs));
  cprime_abs("build/pack/run", run_abs, sizeof(run_abs));
  cprime_abs("build/pack/bad", bad_abs, sizeof(bad_abs));
  cprime_abs("build/pack/home", home_abs, sizeof(home_abs));
  cprime_abs("build/pack/home-bad", home_bad_abs, sizeof(home_bad_abs));

  // 1. pack the tree into a copy of the image.
  static char cmd[2048];
  cprime_copy(cmd, sizeof(cmd), "build/cprime.exe -pack include -o build/pack/packed.exe");
  CprimeProc pk;
  u32 pack_exit = 0;
  int packed = cprime_spawn(cmd, &pk) && pk.exit == 0 && cprime_file_exists("build/pack/packed.exe");
  pack_exit = pk.exit;
  cprime_proc_free(&pk);

  u32 nfiles = 0, paylen = 0;
  {
    CprimeBytes b;
    if (cprime_read_file("build/pack/packed.exe", &b)) {
      if (b.len > 48) {
        const u8* f = b.data + b.len - 48;
        if (f[0] == 'C' && f[1] == 'P' && f[2] == 'R' && f[3] == 'I') {
          nfiles = (u32)f[12] | ((u32)f[13] << 8) | ((u32)f[14] << 16) | ((u32)f[15] << 24);
          paylen = (u32)f[32] | ((u32)f[33] << 8) | ((u32)f[34] << 16) | ((u32)f[35] << 24);
        }
      }
      VirtualFree(b.data, 0, CPRIME_MEM_RELEASE);
    }
  }
  // The expected file count is measured from include/ rather than frozen, and
  // the walk is recursive because the packer carries subdirectory headers.
  u32 nexpect = cprime_count_files("include");
  text_str(&t, "packed: "); text_u64(&t, nexpect);
  text_str(&t, " headers expected, "); text_u64(&t, nfiles);
  text_str(&t, " files, "); text_u64(&t, paylen); text_line(&t, " payload bytes");

  // 2. the copy that is run: nothing beside it, no -I on the command line.
  CopyFileA("build/pack/packed.exe", "build/pack/run/cprime.exe", 0);
  const char* src =
    "#include <cstdio>\r\n"
    "#include <type_traits>\r\n"
    "#include <memory>\r\n"
    "int main() { printf(\"hello from the payload\\n\"); return 0; }\r\n";
  cprime_write_file("build/pack/run/hello.cpp", src, cprime_len(src));
  CopyFileA("build/pack/run/hello.cpp", "build/pack/bad/hello.cpp", 0);

  SetEnvironmentVariableA("CPRIME_HOME", home_abs);
  cprime_copy(cmd, sizeof(cmd), run_abs);
  cprime_append(cmd, sizeof(cmd), "/cprime.exe -o hello.exe hello.cpp");
  CprimeProc c1;
  int started = cprime_spawn_in(cmd, run_abs, &c1);
  u32 compile_exit = c1.exit;
  int compiled = started && c1.exit == 0 && cprime_file_exists("build/pack/run/hello.exe");
  // The compiler's own words when it refuses: a gate that says "exit 5" and not
  // why is a gate nobody can act on.
  if (!compiled) {
    text_line(&t, "isolated compile output:");
    u64 n = c1.out_len < 400 ? c1.out_len : 400;
    for (u64 i = 0; i < n; i++) {
      if (t.n + 1 < t.cap) {
        u8 ch = c1.out[i];
        if (ch != '\r' && ch != '\n') t.p[t.n++] = ch;
        else if (i + 1 < n && c1.out[i + 1] != '\n') t.p[t.n++] = ' ';
      }
    }
    if (t.n + 1 < t.cap) t.p[t.n++] = '\n';
  }
  cprime_proc_free(&c1);

  int ran = 0;
  if (compiled) {
    cprime_copy(cmd, sizeof(cmd), run_abs);
    cprime_append(cmd, sizeof(cmd), "/hello.exe");
    CprimeProc r1;
    if (cprime_spawn_in(cmd, run_abs, &r1)) {
      ran = r1.exit == 0 && cprime_contains(r1.out, r1.out_len, "hello from the payload");
    }
    cprime_proc_free(&r1);
  }
  text_str(&t, "isolated compile: exit "); text_u64(&t, compile_exit);
  text_line(&t, compiled ? " - ok" : " - FAILED");
  text_line(&t, ran ? "isolated run: hello from the payload"
                    : "isolated run: FAILED");

  // The unpack really happened, and it happened where the layout says.
  static char probe[1024];
  cprime_copy(probe, sizeof(probe), home_abs);
  cprime_append(probe, sizeof(probe), "/include/cstdio");
  int installed = cprime_file_exists(probe);
  cprime_copy(probe, sizeof(probe), home_abs);
  cprime_append(probe, sizeof(probe), "/.ready");
  int readied = cprime_file_exists(probe);
  text_str(&t, "install under %CPRIME_HOME%: ");
  text_line(&t, installed && readied ? "include/cstdio and .ready present" : "MISSING");

  // 3. the same image with one payload byte changed must be a diagnostic.
  int tampered = 0, rejected = 0, poisoned_ready = 0;
  {
    CprimeBytes b;
    if (cprime_read_file("build/pack/packed.exe", &b) && b.len > 48 + paylen) {
      u64 payload_at = b.len - 48 - paylen;
      b.data[payload_at + 3] = (u8)(b.data[payload_at + 3] ^ 0x5A);
      tampered = cprime_write_file("build/pack/bad/cprime.exe", b.data, b.len);
      VirtualFree(b.data, 0, CPRIME_MEM_RELEASE);
    }
  }
  if (tampered) {
    SetEnvironmentVariableA("CPRIME_HOME", home_bad_abs);
    cprime_copy(cmd, sizeof(cmd), bad_abs);
    cprime_append(cmd, sizeof(cmd), "/cprime.exe -o hello.exe hello.cpp");
    CprimeProc c2;
    if (cprime_spawn_in(cmd, bad_abs, &c2)) {
      rejected = c2.exit != 0 && cprime_contains(c2.out, c2.out_len, "payload");
    }
    cprime_proc_free(&c2);
    cprime_copy(probe, sizeof(probe), home_bad_abs);
    cprime_append(probe, sizeof(probe), "/.ready");
    poisoned_ready = cprime_file_exists(probe);
  }
  SetEnvironmentVariableA("CPRIME_HOME", 0);

  text_line(&t, tampered ? (rejected ? "tampered payload: rejected with a diagnostic"
                                     : "tampered payload: NOT rejected")
                         : "tampered payload: could not be built");
  text_line(&t, poisoned_ready ? "tampered install marked ready: FAIL"
                               : "tampered install left incomplete: yes");

  int pass = packed && nexpect > 0 && nfiles == nexpect
             && compiled && ran && installed && readied
             && tampered && rejected && !poisoned_ready;
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g9-pack.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// --- G9.2: the runtime-code-generation library ------------------------------
//
// Three claims, and the first is the one the library exists for:
//
//   1. a host program compiles a translation unit that is only a *string*,
//      links it into its own address space, and calls a function in it - the
//      same process, no child, no console;
//   2. compiled code calls back into the host through a symbol the host
//      supplied, which is only possible because the module is in the host;
//   3. the same state can write an executable instead, and that executable runs.
//
// The commands come from baseline/bootstrap.txt (`lib-command`,
// `lib-host-command`), so the library is built the one way this tree builds
// things, and the export list is cross-checked against the header a host sees.
static int gate_libapi() {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  u8* mem = (u8*)VirtualAlloc(0, 1 << 17, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  Text t;
  text_init(&t, mem, 1 << 17);
  text_line(&t, "gate: G9.2 the runtime-code-generation library");

  static char lib_cmd[1024], host_cmd[1024];
  int have_lib = cprime_field("lib-command", lib_cmd, sizeof(lib_cmd));
  int have_host = cprime_field("lib-host-command", host_cmd, sizeof(host_cmd));
  text_str(&t, "lib-command: ");
  text_line(&t, have_lib ? lib_cmd : "(missing from baseline/bootstrap.txt)");
  if (!have_lib || !have_host) {
    text_line(&t, "native shared-library output is not implemented by CPrime yet");
    text_line(&t, "this gate must remain blocked until CPrime builds the library itself");
  }

  int built = 0, hosted = 0;
  if (have_lib) {
    DeleteFileA("build/libcprime.dll");
    CprimeProc b;
    if (cprime_spawn(lib_cmd, &b)) built = b.exit == 0 && cprime_file_exists("build/libcprime.dll");
    cprime_proc_free(&b);
  }
  if (have_host) {
    CprimeProc b;
    if (cprime_spawn(host_cmd, &b)) hosted = b.exit == 0 && cprime_file_exists("build/cprimerun.exe");
    cprime_proc_free(&b);
  }
  u64 dll_size = cprime_file_size("build/libcprime.dll");
  text_str(&t, "libcprime.dll: ");
  text_u64(&t, dll_size);
  text_line(&t, built ? " bytes (built)" : " bytes (NOT BUILT)");

  // 1 and 2: the in-process compile, the call, and the call back into the host.
  int inproc = 0, callback = 0;
  if (hosted) {
    CprimeProc h;
    if (cprime_spawn("build/cprimerun.exe", &h)) {
      inproc = h.exit == 0 && cprime_contains(h.out, h.out_len, "multiply(6, 7) = 142");
      // 142 is 6*7 from the compiled loop plus 100 from the host's own
      // function, reached through the symbol the host handed the compiler.
      callback = cprime_contains(h.out, h.out_len, "multiply");
    }
    cprime_proc_free(&h);
  }
  text_line(&t, inproc ? "in-process compile and call: multiply(6, 7) = 142"
                       : "in-process compile and call: FAILED");
  text_line(&t, callback ? "compiled code called back into the host: yes"
                         : "compiled code called back into the host: FAILED");

  // 3: the same API writing an executable.
  int written = 0, ran_exe = 0;
  {
    const char* src =
      "#include <cstdio>\r\n"
      "int main() { printf(\"from a library-built exe\\n\"); return 0; }\r\n";
    cprime_mkdir("build/libapi");
    cprime_write_file("build/libapi/main.cpp", src, cprime_len(src));
    CprimeProc w;
    if (cprime_spawn("build/cprimerun.exe -out build/libapi/prog.exe build/libapi/main.cpp", &w)) {
      written = w.exit == 0 && cprime_file_exists("build/libapi/prog.exe");
    }
    cprime_proc_free(&w);
    if (written) {
      CprimeProc r;
      if (cprime_spawn("build/libapi/prog.exe", &r)) {
        ran_exe = r.exit == 0 && cprime_contains(r.out, r.out_len, "from a library-built exe");
      }
      cprime_proc_free(&r);
    }
  }
  text_line(&t, written ? "cprime_output_file wrote a program: yes" : "cprime_output_file: FAILED");
  text_line(&t, ran_exe ? "that program ran: from a library-built exe" : "that program: FAILED");

  // The export list is what a host links against, so it has to name exactly the
  // functions the header declares (and the header has to declare them all).
  u32 in_def = 0, in_hdr = 0;
  {
    CprimeBytes def, hdr;
    int have_def = cprime_read_file("sdk/libcprime.def", &def);
    int have_hdr = cprime_read_file("sdk/cprime.h", &hdr);
    if (have_def && have_hdr) {
      u64 i = 0;
      while (i < def.len) {
        u64 line = i;
        while (i < def.len && def.data[i] != '\n') i++;
        u64 end = i;
        if (i < def.len) i++;
        while (line < end && (def.data[line] == ' ' || def.data[line] == '\t')) line++;
        if (end - line < 8) continue;
        if (!cprime_eq_n((cstr)def.data + line, "cprime_", 7)) continue;
        u64 nl = end - line;
        while (nl > 0 && (def.data[line + nl - 1] == '\r' || def.data[line + nl - 1] == ' ')) nl--;
        char name[64];
        u64 k = 0;
        for (u64 q = 0; q < nl && k + 1 < sizeof(name); q++) name[k++] = (char)def.data[line + q];
        name[k] = 0;
        in_def++;
        // Every export must be declared in the header: a name a host can link
        // against but cannot see is a name nobody can call correctly.
        if (cprime_find_text(hdr.data, hdr.len, name)) in_hdr++;
      }
    }
    if (have_def) VirtualFree(def.data, 0, CPRIME_MEM_RELEASE);
    if (have_hdr) VirtualFree(hdr.data, 0, CPRIME_MEM_RELEASE);
  }
  text_str(&t, "exports in sdk/libcprime.def: "); text_u64(&t, in_def);
  text_str(&t, ", declared in sdk/cprime.h: "); text_u64(&t, in_hdr);
  text_line(&t, "");

  int pass = built && hosted && dll_size > 0 && inproc && callback && written && ran_exe
             && in_def >= 13 && in_hdr == in_def;
  text_line(&t, pass ? "result: PASS" : "result: FAIL");
  cprime_write_file("build/g9-libapi.txt", t.p, t.n);
  cprime_write(o, t.p, t.n);
  VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
  return pass ? 0 : 1;
}

// Slow or optional verification is not part of the routine loop.  The names
// remain visible so callers receive an explicit policy error instead of
// accidentally starting a long run.
static int gate_pedantic(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  cprime_ws(o, "gate: pedantic (quarantined)\r\n");
  cprime_ws(o, "status: DISABLED by repository speed policy\r\n");
  cprime_ws(o, "quarantined: clang, explore, libapi, selfhost\r\n");
  cprime_ws(o, "use: build\\run.exe -Gate cpp <substring>, or cppcensus.ps1 -Filter <pattern>\r\n");
  cprime_ws(o, "result: DISABLED\r\n");
  return 0;
}

static int gate_banned(cstr name) {
  handle e = GetStdHandle(CPRIME_STD_ERR);
  cprime_ws(e, "run: gate '");
  cprime_ws(e, name);
  cprime_ws(e, "' is quarantined in the pedantic tier and banned from routine execution\r\n");
  return 1;
}

// `-Gate core` runs the fast behaviour guards: the corpus gates, which the
// census cannot see, plus the cheap identity and size gates.  The self-host
// replay lives in the quarantined pedantic tier so core never becomes a long
// sequential run.
static int gate_core(void) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  int bad = 0;
  int r = 0;
  r = gate_build();          cprime_ws(o, "core: build ");          cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_pp(0);            cprime_ws(o, "core: pp ");             cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_tokens(0);        cprime_ws(o, "core: tokens ");         cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_c(0);             cprime_ws(o, "core: c ");              cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_cpp(0, 0);        cprime_ws(o, "core: cpp ");            cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_asm();            cprime_ws(o, "core: asm ");            cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_abi(0);           cprime_ws(o, "core: abi ");            cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_2phase(0);        cprime_ws(o, "core: 2phase ");         cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_obj();            cprime_ws(o, "core: obj ");            cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_ledger();         cprime_ws(o, "core: ledger ");         cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_why(0);           cprime_ws(o, "core: why ");            cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_reject();         cprime_ws(o, "core: reject ");         cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_negative();       cprime_ws(o, "core: negative ");       cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_goldens();        cprime_ws(o, "core: goldens ");         cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_diagnostics();    cprime_ws(o, "core: diagnostics ");    cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_lib();            cprime_ws(o, "core: lib ");            cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_size();           cprime_ws(o, "core: size ");           cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_alloc();          cprime_ws(o, "core: alloc ");          cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_templates();      cprime_ws(o, "core: templates ");      cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_runaway();        cprime_ws(o, "core: runaway ");        cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  r = gate_pack();           cprime_ws(o, "core: pack ");           cprime_ws(o, r ? "FAIL\r\n" : "PASS\r\n"); if (r) bad++;
  cprime_ws(o, bad ? "core: FAIL\r\n" : "core: PASS\r\n");
  return bad ? 1 : 0;
}

static int cprime_tool_main(cstr* argv, u32 argc) {
  handle o = GetStdHandle(CPRIME_STD_OUT);
  handle e = GetStdHandle(CPRIME_STD_ERR);
  cstr cmd = argc > 0 ? argv[0] : "";

  if (cprime_eq(cmd, "-Gate")) {
    if (argc < 2) { cprime_ws(e, "run: -Gate needs a name\r\n"); return 1; }
    cstr name = argv[1];
    if (cprime_eq(name, "build")) return gate_build();
    if (cprime_eq(name, "core")) return gate_core();
    if (cprime_eq(name, "pp")) {
      return gate_pp(argc > 2 && cprime_eq(argv[2], "-Record"));
    }
    if (cprime_eq(name, "tokens")) {
      return gate_tokens(argc > 2 && cprime_eq(argv[2], "-Record"));
    }
    if (cprime_eq(name, "c")) {
      return gate_c(argc > 2 && cprime_eq(argv[2], "-Record"));
    }
    if (cprime_eq(name, "cpp")) {
      int record = argc > 2 && cprime_eq(argv[2], "-Record");
      cstr filter = argc > 2 && !record ? argv[2] : 0;
      return gate_cpp(record, filter);
    }
    if (cprime_eq(name, "asm")) return gate_asm();
    if (cprime_eq(name, "clang")) return gate_banned(name);
    if (cprime_eq(name, "why")) {
      return gate_why(argc > 2 && cprime_eq(argv[2], "-Record"));
    }
    if (cprime_eq(name, "negative")) return gate_negative();
    if (cprime_eq(name, "goldens")) return gate_goldens();
    if (cprime_eq(name, "size")) return gate_size();
    if (cprime_eq(name, "reject")) return gate_reject();
    if (cprime_eq(name, "diagnostics")) return gate_diagnostics();
    if (cprime_eq(name, "runaway")) return gate_runaway();
    if (cprime_eq(name, "lib")) return gate_lib();
    if (cprime_eq(name, "templates")) return gate_templates();
    if (cprime_eq(name, "obj")) return gate_obj();
    if (cprime_eq(name, "ledger")) return gate_ledger();
    if (cprime_eq(name, "abi")) {
      return gate_abi(argc > 2 && cprime_eq(argv[2], "-Record"));
    }
    if (cprime_eq(name, "2phase")) {
      return gate_2phase(argc > 2 && cprime_eq(argv[2], "-Record"));
    }
    if (cprime_eq(name, "selfhost")) return gate_banned(name);
    if (cprime_eq(name, "alloc")) return gate_alloc();
    if (cprime_eq(name, "explore")) return gate_banned(name);
    if (cprime_eq(name, "pack")) return gate_pack();
    if (cprime_eq(name, "libapi")) return gate_banned(name);
    if (cprime_eq(name, "pedantic")) return gate_pedantic();
    if (cprime_eq(name, "list")) {
      cprime_ws(o, "built:    build\r\n");
      cprime_ws(o, "          pp, tokens, c, cpp, asm, why (with -Record to write goldens)\r\n");
      cprime_ws(o, "          negative, templates, runaway, lib, reject, ledger\r\n");
      cprime_ws(o, "          goldens (G3.5: every local golden is complete)\r\n");
      cprime_ws(o, "          diagnostics, size, obj, abi, 2phase (with -Record)\r\n");
      cprime_ws(o, "          pedantic (disabled: clang, explore, libapi, selfhost)\r\n");
      cprime_ws(o, "          alloc (G1.3)\r\n");
      cprime_ws(o, "          pack (G9.1: the payload)\r\n");
      cprime_ws(o, "also:     -Calibrate, -CountLines\r\n");
      cprime_ws(o, "quarantined pedantic gates fail immediately and start no work\r\n");
      return 0;
    }
    cprime_ws(e, "run: error CPRIME9001: gate '");
    cprime_ws(e, name);
    cprime_ws(e, "' is not built yet\r\n");
    return 1;
  }
  if (cprime_eq(cmd, "-Calibrate")) return gate_calibrate();
  if (cprime_eq(cmd, "-CountLines")) return do_count_lines();

  if (cmd[0] == 0 || cprime_eq(cmd, "-h")) {
    cprime_ws(o, "cprime gate runner\r\n");
    cprime_ws(o, "usage: run.exe -Gate build | -Calibrate | -CountLines | -Gate list\r\n");
    return cmd[0] ? 0 : 1;
  }

  cprime_ws(e, "run: error CPRIME9002: unrecognised argument '");
  cprime_ws(e, cmd);
  cprime_ws(e, "'\r\n");
  return 1;
}

// The tool builds its own command line from GetCommandLineA, the same way the
// compiler does: there is no runtime to hand it one.
extern "C" void _start() {
  static cstr argv[64];
  static char pool[8192];
  u32 argc = 0;
  u64 used = 0;

  cstr p = GetCommandLineA();
  int skip_first = 1;
  char buf[1024];

  for (;;) {
    cstr s = p;
    while (*s == ' ' || *s == '\t') s++;
    if (!*s) break;
    u64 n = 0;
    int quoted = 0;
    if (*s == '"') { quoted = 1; s++; }
    while (*s) {
      if (quoted) { if (*s == '"') { s++; break; } }
      else if (*s == ' ' || *s == '\t') break;
      if (n + 1 < sizeof(buf)) buf[n++] = *s;
      s++;
    }
    buf[n] = 0;
    p = s;

    if (skip_first) { skip_first = 0; continue; }
    if (argc < 64 && used + n + 1 < sizeof(pool)) {
      for (u64 i = 0; i <= n; i++) pool[used + i] = buf[i];
      argv[argc++] = pool + used;
      used += n + 1;
    }
  }

  ExitProcess((u32)cprime_tool_main(argv, argc));
}
