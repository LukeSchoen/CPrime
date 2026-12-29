#ifndef CPRIME_TCHAR_H
#define CPRIME_TCHAR_H

#include <windows.h>

#ifdef UNICODE
typedef wchar_t TCHAR;
typedef const wchar_t* LPCTSTR;
#define GetModuleBaseName GetModuleBaseNameW
#define _T(x) L##x
#else
typedef char TCHAR;
typedef const char* LPCTSTR;
#define GetModuleBaseName GetModuleBaseNameA
#define _T(x) x
#endif

#define _tcslen strlen

#endif
