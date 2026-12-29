#ifndef CPRIME_BASETYPS_H
#define CPRIME_BASETYPS_H

#include <windows.h>

typedef unsigned long ULONG;
typedef const char* PCSTR;
typedef const wchar_t* PCWSTR;
typedef char* PSTR;
typedef wchar_t* PWSTR;

#define STDMETHODCALLTYPE
#define STDAPICALLTYPE
#define DECLSPEC_IMPORT
#define EXTERN_C extern "C"
#define STDAPI extern "C" HRESULT WINAPI
#define STDAPI_(type) extern "C" type WINAPI
#define STDMETHOD(method) virtual HRESULT STDMETHODCALLTYPE method
#define STDMETHOD_(type, method) virtual type STDMETHODCALLTYPE method
#define PURE
#define THIS
#define THIS_
#define __MIDL_CONST const

#endif
