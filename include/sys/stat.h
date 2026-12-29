// cprime's shipped <sys/stat.h> - the file-status structure and the wide and
// narrow entry points the CRT publishes.  The layout below is the Microsoft
// x64 `_stat64`: the CRT writes into this object, so the field offsets are a
// contract, not a description.
#ifndef CPRIME_SYS_STAT_H
#define CPRIME_SYS_STAT_H

#ifndef CPRIME_DEV_T
#define CPRIME_DEV_T
typedef unsigned int _dev_t;
typedef unsigned short _ino_t;
typedef long long _time64_t;
#endif

struct _stat64 {
  _dev_t st_dev;
  _ino_t st_ino;
  unsigned short st_mode;
  short st_nlink;
  short st_uid;
  short st_gid;
  _dev_t st_rdev;
  long long st_size;
  _time64_t st_atime;
  _time64_t st_mtime;
  _time64_t st_ctime;
};
typedef struct _stat64 _stat64_t;
typedef struct _stat64 _stat;
typedef struct _stat64 _stat64_data;

extern "C" int _wstat64(const wchar_t*, _stat64_t*);

#define _S_IFMT   0xF000
#define _S_IFDIR  0x4000
#define _S_IFREG  0x8000
#define _S_IREAD  0x0100
#define _S_IWRITE 0x0080
#define _S_IEXEC  0x0040
#define S_IFMT    _S_IFMT
#define S_IFDIR   _S_IFDIR
#define S_IFREG   _S_IFREG
#define S_IREAD   _S_IREAD
#define S_IWRITE  _S_IWRITE
#define S_IEXEC   _S_IEXEC

#endif
