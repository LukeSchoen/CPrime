// cprime's shipped <process.h> - the process and exec surface a Windows program
// finds here.  It re-publishes <cstdlib>'s process-termination names, because a
// translation unit that sees this header first must still be able to spell
// `_Exit`, `exit` and `abort` through <cstdlib>.
#ifndef CPRIME_PROCESS_H
#define CPRIME_PROCESS_H

#include <cstdlib>

extern "C" int   _spawnv(int, const char*, const char* const*);
extern "C" int   _spawnvp(int, const char*, const char* const*);
extern "C" int   _spawnve(int, const char*, const char* const*, const char* const*);
extern "C" int   _execv(const char*, const char* const*);
extern "C" int   _execve(const char*, const char* const*, const char* const*);
extern "C" int   _execvp(const char*, const char* const*);
extern "C" int   _getpid(void);
extern "C" void  _exit(int);

#endif
