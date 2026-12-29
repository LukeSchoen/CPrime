#ifndef CPRIME_WINCRYPT_H
#define CPRIME_WINCRYPT_H

#include <windows.h>

typedef unsigned long long HCRYPTPROV;

extern "C" BOOL CryptAcquireContextA(HCRYPTPROV*, LPCSTR, LPCSTR, DWORD, DWORD);
extern "C" BOOL CryptGenRandom(HCRYPTPROV, DWORD, BYTE*);
extern "C" BOOL CryptReleaseContext(HCRYPTPROV, DWORD);
#ifdef UNICODE
#define CryptAcquireContext CryptAcquireContextW
#else
#define CryptAcquireContext CryptAcquireContextA
#endif

#endif
