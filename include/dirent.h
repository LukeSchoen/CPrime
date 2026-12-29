// cprime's shipped <dirent.h> - the Microsoft-compatible directory stream used
// by CL's portable helpers.  The implementation is header-only, like the
// upstream compatibility header CL vendors.
#ifndef CPRIME_DIRENT_H
#define CPRIME_DIRENT_H

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <errno.h>
#include <sys/stat.h>

#ifndef PATH_MAX
#define PATH_MAX MAX_PATH
#endif

struct dirent {
  long d_ino;
  unsigned short d_reclen;
  size_t d_namlen;
  int d_type;
  char d_name[PATH_MAX + 1];
};

typedef struct DIR {
  struct dirent ent;
  WIN32_FIND_DATAA data;
  HANDLE handle;
  int cached;
} DIR;

static inline DIR* opendir(const char* dirname) {
  if (!dirname || !dirname[0]) { errno = ENOENT; return 0; }
  size_t n = strlen(dirname);
  char* pattern = (char*)malloc(n + 3);
  if (!pattern) { errno = ENOMEM; return 0; }
  memcpy(pattern, dirname, n);
  if (n && pattern[n - 1] != '\\' && pattern[n - 1] != '/') pattern[n++] = '\\';
  pattern[n++] = '*';
  pattern[n] = 0;
  DIR* dir = (DIR*)malloc(sizeof(DIR));
  if (!dir) { free(pattern); errno = ENOMEM; return 0; }
  dir->handle = FindFirstFileA(pattern, &dir->data);
  free(pattern);
  if (dir->handle == INVALID_HANDLE_VALUE) { free(dir); errno = ENOENT; return 0; }
  dir->cached = 1;
  return dir;
}

static inline struct dirent* readdir(DIR* dir) {
  if (!dir) { errno = EBADF; return 0; }
  if (!dir->cached && !FindNextFileA(dir->handle, &dir->data)) return 0;
  dir->cached = 0;
  size_t n = 0;
  while (n < PATH_MAX && dir->data.cFileName[n]) {
    dir->ent.d_name[n] = dir->data.cFileName[n];
    n++;
  }
  dir->ent.d_name[n] = 0;
  dir->ent.d_namlen = n;
  dir->ent.d_reclen = sizeof(struct dirent);
  dir->ent.d_ino = 0;
  dir->ent.d_type = (dir->data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                      ? _S_IFDIR : _S_IFREG;
  return &dir->ent;
}

static inline int closedir(DIR* dir) {
  if (!dir) { errno = EBADF; return -1; }
  if (dir->handle != INVALID_HANDLE_VALUE) FindClose(dir->handle);
  free(dir);
  return 0;
}

static inline void rewinddir(DIR* dir) {
  (void)dir;
}

// CL's vendored portable directory helper also exposes the wide-character
// Win32 form (`_WDIR`, `_wopendir`, `_wreaddir`, `_wclosedir`).  The compiler's
// shipped header shadows that helper, so mirror the same surface here.  Its
// `data` member intentionally has WIN32_FIND_DATAW type, matching CL's use of
// `dir->data.nFileSizeHigh` and the FILETIME fields.
struct _wdirent {
  long d_ino;
  unsigned short d_reclen;
  size_t d_namlen;
  int d_type;
  wchar_t d_name[PATH_MAX + 1];
};

typedef struct _WDIR {
  struct _wdirent ent;
  WIN32_FIND_DATAW data;
  HANDLE handle;
  int cached;
} _WDIR;

static inline _WDIR* _wopendir(const wchar_t* dirname) {
  if (!dirname || !dirname[0]) { errno = ENOENT; return 0; }
  size_t n = 0;
  while (n < PATH_MAX && dirname[n]) n++;
  wchar_t* pattern = (wchar_t*)malloc((n + 3) * sizeof(wchar_t));
  if (!pattern) { errno = ENOMEM; return 0; }
  for (size_t i = 0; i < n; i++) pattern[i] = dirname[i];
  if (n && pattern[n - 1] != L'\\' && pattern[n - 1] != L'/')
    pattern[n++] = L'\\';
  pattern[n++] = L'*';
  pattern[n] = 0;
  _WDIR* dir = (_WDIR*)malloc(sizeof(_WDIR));
  if (!dir) { free(pattern); errno = ENOMEM; return 0; }
  dir->handle = FindFirstFileW(pattern, &dir->data);
  free(pattern);
  if (dir->handle == INVALID_HANDLE_VALUE) {
    free(dir);
    errno = ENOENT;
    return 0;
  }
  dir->cached = 1;
  return dir;
}

static inline struct _wdirent* _wreaddir(_WDIR* dir) {
  if (!dir) { errno = EBADF; return 0; }
  if (!dir->cached && !FindNextFileW(dir->handle, &dir->data)) return 0;
  dir->cached = 0;
  size_t n = 0;
  while (n < PATH_MAX && dir->data.cFileName[n]) {
    dir->ent.d_name[n] = dir->data.cFileName[n];
    n++;
  }
  dir->ent.d_name[n] = 0;
  dir->ent.d_namlen = n;
  dir->ent.d_reclen = sizeof(struct _wdirent);
  dir->ent.d_ino = 0;
  dir->ent.d_type = (dir->data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                      ? _S_IFDIR : _S_IFREG;
  return &dir->ent;
}

static inline int _wclosedir(_WDIR* dir) {
  if (!dir) { errno = EBADF; return -1; }
  if (dir->handle != INVALID_HANDLE_VALUE) FindClose(dir->handle);
  free(dir);
  return 0;
}

static inline void _wrewinddir(_WDIR* dir) {
  (void)dir;
}

#define DT_UNKNOWN 0
#define DT_REG     _S_IFREG
#define DT_DIR     _S_IFDIR

#endif
