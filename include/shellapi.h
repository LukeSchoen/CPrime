#ifndef CPRIME_SHELLAPI_H
#define CPRIME_SHELLAPI_H

#include <windows.h>

#ifndef SW_SHOWNORMAL
#define SW_SHOWNORMAL 1
#endif

#ifdef __cplusplus
extern "C" {
#endif

HINSTANCE ShellExecuteA(HWND hwnd, LPCSTR operation, LPCSTR file,
                        LPCSTR parameters, LPCSTR directory, int show);

#ifdef __cplusplus
}
#endif

#endif
