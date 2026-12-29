// cprime's shipped <direct.h> - Microsoft CRT directory operations.
#ifndef CPRIME_DIRECT_H
#define CPRIME_DIRECT_H

#include <cstddef>

extern "C" int   _chdir(const char*);
extern "C" int   _wchdir(const wchar_t*);
extern "C" char* _getcwd(char*, int);
extern "C" wchar_t* _wgetcwd(wchar_t*, int);
extern "C" int   _mkdir(const char*);
extern "C" int   _wmkdir(const wchar_t*);
extern "C" int   _rmdir(const char*);
extern "C" int   _wrmdir(const wchar_t*);

#define _MAX_PATH 260
#define _MAX_DRIVE 3
#define _MAX_DIR 256
#define _MAX_FNAME 256
#define _MAX_EXT 256

#endif
