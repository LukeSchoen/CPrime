// cprime's shipped <io.h> - low-level Microsoft CRT file handles.
#ifndef CPRIME_IO_H
#define CPRIME_IO_H

#include <cstddef>
#include <sys/types.h>
#include <sys/stat.h>

#ifndef CPRIME_DEV_T
#define CPRIME_DEV_T
typedef unsigned int _dev_t;
typedef unsigned short _ino_t;
typedef long long _time64_t;
#endif

extern "C" int   _access(const char*, int);
extern "C" int   _chmod(const char*, int);
extern "C" int   _close(int);
extern "C" int   _commit(int);
extern "C" int   _creat(const char*, int);
extern "C" int   _dup(int);
extern "C" int   _dup2(int, int);
extern "C" int   _eof(int);
extern "C" long long _filelengthi64(int);
extern "C" int   _fstat64(int, _stat64_t*);
extern "C" long long _lseeki64(int, long long, int);
extern "C" int   _open(const char*, int, ...);
extern "C" int   _read(int, void*, unsigned int);
extern "C" int   _setmode(int, int);
extern "C" int   _unlink(const char*);
extern "C" int   _write(int, const void*, unsigned int);

#define _O_RDONLY   0x0000
#define _O_WRONLY   0x0001
#define _O_RDWR     0x0002
#define _O_APPEND   0x0008
#define _O_CREAT    0x0100
#define _O_TRUNC    0x0200
#define _O_EXCL     0x0400
#define _O_BINARY   0x8000
#define _O_TEXT     0x4000

#define _S_IREAD    0x0100
#define _S_IWRITE   0x0080
#define _S_IEXEC    0x0040

#define _A_NORMAL   0x00
#define _A_RDONLY   0x01
#define _A_HIDDEN   0x02
#define _A_SYSTEM   0x04
#define _A_SUBDIR   0x10
#define _A_ARCH     0x20

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#endif
