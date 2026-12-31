// Linux host adapters for the compiler's small Win32-shaped OS interface.
//
// This layer is used only by the optional native Linux host build. The compiler
// target remains selected independently with `-target linux`.

#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CPRIME_LINUX_PROC_BASE 0x10000000
#define CPRIME_LINUX_HANDLE(fd) ((handle)(uptr)((fd) + 1))
#define CPRIME_LINUX_FD(h) ((int)((uptr)(h) - 1))

typedef unsigned long uptr;

static int cprime_linux_argc;
static char** cprime_linux_argv;
static char cprime_linux_cmdline[65536];
static int cprime_linux_error;

typedef struct CprimeLinuxMap {
  void* p;
  u64 n;
} CprimeLinuxMap;
static CprimeLinuxMap cprime_linux_maps[8192];

typedef struct CprimeLinuxFind {
  glob_t files;
  size_t at;
} CprimeLinuxFind;

typedef struct CprimeLinuxProc {
  pid_t pid;
  int done;
  u32 code;
} CprimeLinuxProc;
static CprimeLinuxProc cprime_linux_procs[256];
static u32 cprime_linux_nprocs;

handle GetStdHandle(u32 which) {
  if (which == CPRIME_STD_IN) return CPRIME_LINUX_HANDLE(0);
  if (which == CPRIME_STD_OUT) return CPRIME_LINUX_HANDLE(1);
  if (which == CPRIME_STD_ERR) return CPRIME_LINUX_HANDLE(2);
  return (handle)CPRIME_INVALID_HANDLE;
}

int WriteFile(handle h, const void* buf, u32 n, u32* wrote, void* ov) {
  (void)ov;
  ssize_t r = write(CPRIME_LINUX_FD(h), buf, n);
  if (r < 0) { cprime_linux_error = errno; if (wrote) *wrote = 0; return 0; }
  if (wrote) *wrote = (u32)r;
  return 1;
}

int ReadFile(handle h, void* buf, u32 n, u32* got, void* ov) {
  (void)ov;
  ssize_t r = read(CPRIME_LINUX_FD(h), buf, n);
  if (r < 0) { cprime_linux_error = errno; if (got) *got = 0; return 0; }
  if (got) *got = (u32)r;
  return 1;
}

u32 GetLastError(void) {
  if (cprime_linux_error == EACCES || cprime_linux_error == EPERM) return CPRIME_ERROR_ACCESS_DENIED;
  if (cprime_linux_error == EPIPE) return CPRIME_ERROR_BROKEN_PIPE;
  if (cprime_linux_error == EAGAIN) return CPRIME_ERROR_HANDLE_EOF;
  return (u32)cprime_linux_error;
}

handle CreateFileA(cstr name, u32 access, u32 share, void* sa, u32 disp,
                   u32 flags, handle proto) {
  (void)share; (void)sa; (void)flags; (void)proto;
  int mode = (access & CPRIME_ACCESS_WRITE) ? O_WRONLY | O_CREAT : O_RDONLY;
  if (access & CPRIME_ACCESS_READ) mode = (access & CPRIME_ACCESS_WRITE)
      ? O_RDWR | O_CREAT : O_RDONLY;
  int fd = open(name, mode | (disp == CPRIME_CREATE_ALWAYS ? O_TRUNC : 0), 0666);
  if (fd < 0) {
    cprime_linux_error = errno;
    return (handle)CPRIME_INVALID_HANDLE;
  }
  return CPRIME_LINUX_HANDLE(fd);
}

int CloseHandle(handle h) {
  uptr value = (uptr)h;
  if (value >= CPRIME_LINUX_PROC_BASE) return 1;
  return close(CPRIME_LINUX_FD(h)) == 0;
}

int GetFileSizeEx(handle h, i64* size) {
  struct stat st;
  if (fstat(CPRIME_LINUX_FD(h), &st) != 0) { cprime_linux_error = errno; return 0; }
  *size = (i64)st.st_size;
  return 1;
}

void* VirtualAlloc(void* at, u64 bytes, u32 type, u32 protect) {
  (void)at; (void)type;
  int flags = MAP_PRIVATE | MAP_ANONYMOUS;
  int prot = PROT_READ | PROT_WRITE;
  if (protect & CPRIME_PAGE_EXECUTE_READ) prot |= PROT_EXEC;
  if (protect & CPRIME_PAGE_EXECUTE_READWRITE) prot |= PROT_EXEC;
  size_t n = (size_t)((bytes + 4095) & ~4095ull);
  void* p = mmap(0, n ? n : 4096, prot, flags, -1, 0);
  if (p == MAP_FAILED) { cprime_linux_error = errno; return 0; }
  for (u32 i = 0; i < sizeof(cprime_linux_maps) / sizeof(cprime_linux_maps[0]); i++) {
    if (!cprime_linux_maps[i].p) {
      cprime_linux_maps[i].p = p;
      cprime_linux_maps[i].n = n ? n : 4096;
      return p;
    }
  }
  munmap(p, n ? n : 4096);
  return 0;
}

int VirtualFree(void* p, u64 bytes, u32 type) {
  (void)bytes; (void)type;
  for (u32 i = 0; i < sizeof(cprime_linux_maps) / sizeof(cprime_linux_maps[0]); i++) {
    if (cprime_linux_maps[i].p == p) {
      int ok = munmap(p, (size_t)cprime_linux_maps[i].n) == 0;
      cprime_linux_maps[i].p = 0;
      cprime_linux_maps[i].n = 0;
      return ok;
    }
  }
  return 0;
}

int VirtualProtect(void* p, u64 bytes, u32 protect, u32* old) {
  (void)old;
  int prot = PROT_READ;
  if (protect & CPRIME_PAGE_READWRITE) prot |= PROT_WRITE;
  if (protect & CPRIME_PAGE_EXECUTE_READ) prot |= PROT_EXEC;
  if (protect & CPRIME_PAGE_EXECUTE_READWRITE) prot |= PROT_WRITE | PROT_EXEC;
  uptr lo = (uptr)p & ~(uptr)4095;
  uptr hi = ((uptr)p + (uptr)bytes + 4095) & ~(uptr)4095;
  return mprotect((void*)lo, hi - lo, prot) == 0;
}

int FlushInstructionCache(handle proc, const void* at, u64 bytes) {
  (void)proc;
  __builtin___clear_cache((char*)at, (char*)at + bytes);
  return 1;
}

void ExitProcess(u32 code) { exit((int)code); }

cstr GetCommandLineA(void) {
  u32 n = 0;
  cprime_linux_cmdline[0] = 0;
  for (int i = 0; i < cprime_linux_argc; i++) {
    if (i && n + 1 < sizeof(cprime_linux_cmdline)) cprime_linux_cmdline[n++] = ' ';
    int quote = strchr(cprime_linux_argv[i], ' ') != 0 || strchr(cprime_linux_argv[i], '\t') != 0;
    if (quote && n + 1 < sizeof(cprime_linux_cmdline)) cprime_linux_cmdline[n++] = '"';
    for (cstr p = cprime_linux_argv[i]; *p && n + 2 < sizeof(cprime_linux_cmdline); p++) {
      if (*p == '"' || *p == '\\') cprime_linux_cmdline[n++] = '\\';
      cprime_linux_cmdline[n++] = *p;
    }
    if (quote && n + 1 < sizeof(cprime_linux_cmdline)) cprime_linux_cmdline[n++] = '"';
  }
  cprime_linux_cmdline[n] = 0;
  return cprime_linux_cmdline;
}

int QueryPerformanceCounter(i64* count) {
  struct timespec ts;
  if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
  *count = (i64)ts.tv_sec * 1000000000ll + ts.tv_nsec;
  return 1;
}

int QueryPerformanceFrequency(i64* frequency) {
  *frequency = 1000000000ll;
  return 1;
}

u64 GetTickCount64(void) {
  i64 now = 0;
  QueryPerformanceCounter(&now);
  return (u64)(now / 1000000ll);
}

u32 GetCurrentProcessId(void) { return (u32)getpid(); }

u32 GetCurrentDirectoryA(u32 cap, char* buf) {
  if (!getcwd(buf, cap)) return 0;
  return (u32)strlen(buf);
}

u32 GetModuleFileNameA(handle mod, char* buf, u32 cap) {
  (void)mod;
  ssize_t n = readlink("/proc/self/exe", buf, cap ? cap - 1 : 0);
  if (n < 0 || (u32)n >= cap) return 0;
  buf[n] = 0;
  return (u32)n;
}

u32 GetSystemDirectoryA(char* buf, u32 cap) {
  static const char path[] = "/usr/lib";
  u32 n = sizeof(path);
  if (n > cap) return 0;
  memcpy(buf, path, n);
  return n - 1;
}

u32 GetTempPathA(u32 cap, char* buf) {
  const char* path = getenv("TMPDIR");
  if (!path || !*path) path = "/tmp/";
  u32 n = (u32)strlen(path);
  if (n + 2 > cap) return 0;
  memcpy(buf, path, n);
  if (!n || path[n - 1] != '/') buf[n++] = '/';
  buf[n] = 0;
  return n;
}

int DeleteFileA(cstr path) { return unlink(path) == 0; }
handle LoadLibraryA(cstr name) { return dlopen(name, RTLD_NOW | RTLD_LOCAL); }
void* GetProcAddress(handle mod, cstr name) { return dlsym(mod, name); }
handle GetModuleHandleA(cstr name) {
  return dlopen(name ? name : 0, RTLD_NOW | RTLD_LOCAL);
}

int SetFilePointerEx(handle h, i64 dist, i64* new_pos, u32 method) {
  int origin = method == CPRIME_FILE_END ? SEEK_END : SEEK_SET;
  off_t pos = lseek(CPRIME_LINUX_FD(h), (off_t)dist, origin);
  if (pos == (off_t)-1) { cprime_linux_error = errno; return 0; }
  if (new_pos) *new_pos = (i64)pos;
  return 1;
}

u32 GetEnvironmentVariableA(cstr name, char* buf, u32 cap) {
  const char* value = getenv(name);
  if (!value) return 0;
  u32 n = (u32)strlen(value);
  if (n + 1 > cap) return n + 1;
  memcpy(buf, value, n + 1);
  return n;
}

int CreateDirectoryA(cstr path, void* sa) {
  (void)sa;
  return mkdir(path, 0777) == 0;
}

static void cprime_linux_find_fill(CprimeLinuxFind* f, CprimeFindData* data) {
  const char* path = f->files.gl_pathv[f->at];
  const char* base = strrchr(path, '/');
  base = base ? base + 1 : path;
  memset(data, 0, sizeof(*data));
  snprintf(data->name, sizeof(data->name), "%s", base);
  struct stat st;
  if (stat(path, &st) == 0) {
    if (S_ISDIR(st.st_mode)) data->attrs = CPRIME_ATTR_DIRECTORY;
    data->size_lo = (u32)st.st_size;
    data->size_hi = (u32)((u64)st.st_size >> 32);
    data->written.lo = (u32)st.st_mtime;
    data->written.hi = (u32)((u64)st.st_mtime >> 32);
  }
}

handle FindFirstFileA(cstr pattern, CprimeFindData* data) {
  CprimeLinuxFind* f = (CprimeLinuxFind*)calloc(1, sizeof(CprimeLinuxFind));
  if (!f) return (handle)CPRIME_INVALID_HANDLE;
  if (glob(pattern, 0, 0, &f->files) != 0 || !f->files.gl_pathc) {
    globfree(&f->files);
    free(f);
    return (handle)CPRIME_INVALID_HANDLE;
  }
  cprime_linux_find_fill(f, data);
  return f;
}

int FindNextFileA(handle find, CprimeFindData* data) {
  CprimeLinuxFind* f = (CprimeLinuxFind*)find;
  if (++f->at >= f->files.gl_pathc) return 0;
  cprime_linux_find_fill(f, data);
  return 1;
}

int FindClose(handle find) {
  CprimeLinuxFind* f = (CprimeLinuxFind*)find;
  globfree(&f->files);
  free(f);
  return 1;
}

int CreateProcessA(cstr app, char* line, CprimeSecurity* proc_attrs,
                          CprimeSecurity* thread_attrs, int inherit, u32 flags,
                          void* env, cstr cwd, CprimeStartupInfo* si,
                          CprimeProcessInfo* pi) {
  (void)app; (void)proc_attrs; (void)thread_attrs; (void)inherit; (void)flags; (void)env;
  pid_t pid = fork();
  if (pid < 0) return 0;
  if (!pid) {
    if (cwd && chdir(cwd) != 0) _exit(127);
    if (si && (si->flags & 0x100u)) {
      dup2(CPRIME_LINUX_FD(si->std_in), 0);
      dup2(CPRIME_LINUX_FD(si->std_out), 1);
      dup2(CPRIME_LINUX_FD(si->std_err), 2);
    }
    execl("/bin/sh", "sh", "-c", line, (char*)0);
    _exit(127);
  }
  if (cprime_linux_nprocs < sizeof(cprime_linux_procs) / sizeof(cprime_linux_procs[0])) {
    CprimeLinuxProc* p = &cprime_linux_procs[cprime_linux_nprocs++];
    p->pid = pid; p->done = 0; p->code = 0;
  }
  pi->process = (handle)(uptr)(CPRIME_LINUX_PROC_BASE + (u32)pid);
  pi->thread = pi->process;
  pi->pid = (u32)pid;
  pi->tid = (u32)pid;
  return 1;
}

static CprimeLinuxProc* cprime_linux_proc(handle h) {
  pid_t pid = (pid_t)((uptr)h - CPRIME_LINUX_PROC_BASE);
  for (u32 i = 0; i < cprime_linux_nprocs; i++)
    if (cprime_linux_procs[i].pid == pid) return &cprime_linux_procs[i];
  return 0;
}

u32 WaitForSingleObject(handle h, u32 ms) {
  CprimeLinuxProc* p = cprime_linux_proc(h);
  if (!p) return 1;
  int status = 0;
  for (;;) {
    pid_t r = waitpid(p->pid, &status, ms == CPRIME_INFINITE ? 0 : WNOHANG);
    if (r == p->pid) {
      p->done = 1;
      p->code = WIFEXITED(status) ? (u32)WEXITSTATUS(status)
                                  : (u32)(128 + WTERMSIG(status));
      return 0;
    }
    if (r < 0) { cprime_linux_error = errno; return 1; }
    if (ms != CPRIME_INFINITE && !ms) return 258;
    struct timespec pause = { 0, 1000000 };
    nanosleep(&pause, 0);
    if (ms != CPRIME_INFINITE) ms--;
  }
}

int GetExitCodeProcess(handle h, u32* code) {
  CprimeLinuxProc* p = cprime_linux_proc(h);
  if (!p) return 0;
  *code = p->done ? p->code : 259;
  return 1;
}

void GetLocalTime(CprimeSystemTime* out) {
  time_t now = time(0);
  struct tm t;
  localtime_r(&now, &t);
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  out->year = (u16)(t.tm_year + 1900);
  out->month = (u16)(t.tm_mon + 1);
  out->day_of_week = (u16)t.tm_wday;
  out->day = (u16)t.tm_mday;
  out->hour = (u16)t.tm_hour;
  out->minute = (u16)t.tm_min;
  out->second = (u16)t.tm_sec;
  out->millis = (u16)(ts.tv_nsec / 1000000);
}

int CprimeSetExecutableA(cstr path) { return chmod(path, 0755) == 0; }

void cprime_linux_cprime_entry(void);

int main(int argc, char** argv) {
  cprime_linux_argc = argc;
  cprime_linux_argv = argv;
  cprime_linux_cprime_entry();
  return 0;
}
