#ifndef CPRIME_WINHTTP_H
#define CPRIME_WINHTTP_H

#include <windows.h>

typedef void *HINTERNET;

#ifndef WINHTTP_ACCESS_TYPE_DEFAULT_PROXY
#define WINHTTP_ACCESS_TYPE_DEFAULT_PROXY 0
#define WINHTTP_NO_PROXY_NAME ((LPCWSTR)0)
#define WINHTTP_NO_PROXY_BYPASS ((LPCWSTR)0)
#define WINHTTP_NO_REFERER ((LPCWSTR)0)
#define WINHTTP_DEFAULT_ACCEPT_TYPES ((LPCWSTR*)0)
#define WINHTTP_FLAG_SECURE 0x00800000UL
#define WINHTTP_HEADER_NAME_BY_INDEX ((LPCWSTR)0)
#define WINHTTP_NO_HEADER_INDEX ((DWORD*)0)
#define WINHTTP_QUERY_STATUS_CODE 19
#define WINHTTP_QUERY_FLAG_NUMBER 0x20000000UL
#define INTERNET_DEFAULT_HTTPS_PORT 443
#endif

#ifdef __cplusplus
extern "C" {
#endif

HINTERNET WinHttpOpen(LPCWSTR agent, DWORD access_type,
                      LPCWSTR proxy_name, LPCWSTR proxy_bypass, DWORD flags);
BOOL WinHttpSetTimeouts(HINTERNET handle, int resolve, int connect,
                        int send, int receive);
HINTERNET WinHttpConnect(HINTERNET session, LPCWSTR host,
                         unsigned short port, DWORD reserved);
HINTERNET WinHttpOpenRequest(HINTERNET connection, LPCWSTR verb,
                             LPCWSTR object, LPCWSTR version,
                             LPCWSTR referrer, LPCWSTR *accept_types,
                             DWORD flags);
BOOL WinHttpSendRequest(HINTERNET request, LPCWSTR headers,
                        DWORD headers_length, LPVOID optional,
                        DWORD optional_length, DWORD total_length,
                        DWORD_PTR context);
BOOL WinHttpReceiveResponse(HINTERNET request, LPVOID reserved);
BOOL WinHttpQueryHeaders(HINTERNET request, DWORD info_level,
                         LPCWSTR name, LPVOID buffer,
                         DWORD *buffer_length, DWORD *index);
BOOL WinHttpQueryDataAvailable(HINTERNET request, DWORD *available);
BOOL WinHttpReadData(HINTERNET request, LPVOID buffer,
                     DWORD bytes, DWORD *read);
BOOL WinHttpCloseHandle(HINTERNET handle);

#ifdef __cplusplus
}
#endif

#endif
