// cprime's minimal <windows.h> bridge.  It publishes the kernel32 declarations
// the shipped concurrency headers already use directly, so an application can
// spell a Windows thread entry point and the atomics header can exercise it.
// Only the measured CreateThread/WaitForSingleObject surface is here; the full
// Win32 SDK surface remains platform work, not a claim about C++17.
#ifndef CPRIME_WINDOWS_H
#define CPRIME_WINDOWS_H

// CL deliberately defines _WINDOWS_ when it supplies its own lean Win32 type
// surface.  Keep our bridge from redeclaring that surface in the same unit.
#ifndef _WINDOWS_
#define _WINDOWS_

#include <cstddef>

typedef unsigned long DWORD;
typedef unsigned long ULONG;
typedef int LONG;
typedef int BOOL;
typedef int WINBOOL;
typedef long HRESULT;
typedef unsigned int UINT;
typedef unsigned short WORD;
typedef unsigned short USHORT;
typedef unsigned char BYTE;
typedef char CHAR;
typedef wchar_t WCHAR;
typedef unsigned long long ULONG_PTR;
typedef unsigned long long DWORD_PTR;
typedef unsigned long long SIZE_T;
typedef unsigned long long DWORDLONG;
typedef long long LPARAM;
typedef void* HANDLE;
typedef void* LPVOID;
typedef void* HMONITOR;
typedef void* HMODULE;
typedef void* HINSTANCE;
typedef void* HWND;
typedef void* HDC;
typedef void* HGDIOBJ;
typedef void* HKEY;
typedef void* FARPROC;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef wchar_t* LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef char* PSTR;
typedef const char* PCSTR;
typedef unsigned char* LPBYTE;
typedef const void* LPCVOID;
typedef wchar_t* PWSTR;
typedef const wchar_t* PCWSTR;
#ifndef CPRIME_WIN32_FIND_DATAA_DEFINED
#define CPRIME_WIN32_FIND_DATAA_DEFINED 1
typedef struct {
  DWORD dwFileAttributes;
  DWORD ftCreationTime[2];
  DWORD ftLastAccessTime[2];
  DWORD ftLastWriteTime[2];
  DWORD nFileSizeHigh;
  DWORD nFileSizeLow;
  DWORD dwReserved0;
  DWORD dwReserved1;
  char cFileName[260];
  char cAlternateFileName[14];
} WIN32_FIND_DATAA;
#endif
typedef struct {
  DWORD dwFileAttributes;
  DWORD ftCreationTime[2];
  DWORD ftLastAccessTime[2];
  DWORD ftLastWriteTime[2];
  DWORD nFileSizeHigh;
  DWORD nFileSizeLow;
  DWORD dwReserved0;
  DWORD dwReserved1;
  wchar_t cFileName[260];
  wchar_t cAlternateFileName[14];
} WIN32_FIND_DATAW;
typedef unsigned long (*LPTHREAD_START_ROUTINE)(void*);

#define WINAPI
#define STDMETHODCALLTYPE
#define STDAPICALLTYPE
#define DECLSPEC_IMPORT
#define EXTERN_C extern "C"
#define STDAPI extern "C" HRESULT WINAPI
#define STDAPI_(type) extern "C" type WINAPI
#define __C89_NAMELESS
#define __C89_NAMELESSUNIONNAME
#define WAIT_OBJECT_0 0
#define TRUE 1
#define FALSE 0
#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)
#define RPC_E_CHANGED_MODE ((HRESULT)0x80010106L)
#define STGM_READ 0x00000000L
#define PROCESS_QUERY_INFORMATION 0x0400
#define PROCESS_VM_READ 0x0010
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(long long)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010UL
#define FILE_ATTRIBUTE_NORMAL 0x00000080UL
#define PROV_RSA_FULL 1
#define CRYPT_VERIFYCONTEXT 0xF0000000

extern "C" HANDLE CreateThread(void*, unsigned long long,
                               LPTHREAD_START_ROUTINE, LPVOID,
                               DWORD, DWORD*);
extern "C" DWORD WaitForSingleObject(HANDLE, DWORD);
extern "C" DWORD WaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD);
extern "C" HANDLE CreateEventA(void*, BOOL, BOOL, const char*);
extern "C" BOOL SetEvent(HANDLE);
extern "C" BOOL GetExitCodeThread(HANDLE, DWORD*);
extern "C" int CloseHandle(HANDLE);
extern "C" void Sleep(DWORD);
extern "C" HANDLE OpenProcess(DWORD, BOOL, DWORD);
extern "C" DWORD GetCurrentProcessId(void);
extern "C" DWORD GetCurrentDirectoryA(DWORD, char*);
extern "C" DWORD GetCurrentDirectoryW(DWORD, wchar_t*);
extern "C" BOOL EnumProcesses(DWORD*, DWORD, DWORD*);
extern "C" BOOL EnumProcessModules(HANDLE, HMODULE*, DWORD, DWORD*);
extern "C" DWORD GetModuleBaseNameA(HANDLE, HMODULE, char*, DWORD);
extern "C" DWORD GetModuleBaseNameW(HANDLE, HMODULE, wchar_t*, DWORD);
extern "C" HANDLE FindFirstFileW(const wchar_t*, WIN32_FIND_DATAW*);
extern "C" BOOL FindNextFileW(HANDLE, WIN32_FIND_DATAW*);
extern "C" BOOL FindClose(HANDLE);

#define InterlockedIncrement(ptr) \
  ((LONG)__atomic_add_fetch((ptr), 1, 5))
#define InterlockedDecrement(ptr) \
  ((LONG)__atomic_sub_fetch((ptr), 1, 5))

// The user32/gdi32 surface CL's input-dialog unit consumes directly through
// the real Windows headers.  Keep the declarations local to the bridge so a CL
// translation unit that already owns a lean Win32 type surface still skips
// them (its `_WINDOWS_` guard is already set).
#ifndef CALLBACK
#define CALLBACK
#endif
typedef unsigned long long WPARAM;
typedef long long LPARAM;
typedef long long LRESULT;
typedef long long LONG_PTR;
typedef long long INT_PTR;
typedef unsigned long long UINT_PTR;
typedef unsigned long COLORREF;
typedef unsigned short ATOM;
typedef void* HFONT;
typedef void* HBRUSH;
typedef void* HICON;
typedef void* HMENU;
typedef HICON HCURSOR;

typedef struct tagPOINT { LONG x; LONG y; } POINT;
typedef struct tagRECT { LONG left; LONG top; LONG right; LONG bottom; } RECT, *LPRECT;
typedef struct tagLOGFONTW
{
  LONG lfHeight;
  LONG lfWidth;
  LONG lfEscapement;
  LONG lfOrientation;
  LONG lfWeight;
  BYTE lfItalic;
  BYTE lfUnderline;
  BYTE lfStrikeOut;
  BYTE lfCharSet;
  BYTE lfOutPrecision;
  BYTE lfClipPrecision;
  BYTE lfQuality;
  BYTE lfPitchAndFamily;
  WCHAR lfFaceName[32];
} LOGFONTW;
typedef LOGFONTW LOGFONT;

typedef LRESULT (WINAPI *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct tagWNDCLASSEXW
{
  UINT cbSize;
  UINT style;
  WNDPROC lpfnWndProc;
  int cbClsExtra;
  int cbWndExtra;
  HINSTANCE hInstance;
  HICON hIcon;
  HCURSOR hCursor;
  HBRUSH hbrBackground;
  LPCWSTR lpszMenuName;
  LPCWSTR lpszClassName;
  HICON hIconSm;
} WNDCLASSEXW;
typedef WNDCLASSEXW WNDCLASSEX;

typedef struct tagMSG
{
  HWND hwnd;
  UINT message;
  WPARAM wParam;
  LPARAM lParam;
  DWORD time;
  POINT pt;
} MSG, *LPMSG;

#define LF_FACESIZE                   32
#define WS_VISIBLE                    0x10000000L
#define WS_CHILD                      0x40000000L
#define WS_TABSTOP                    0x00010000L
#define WS_VSCROLL                    0x00200000L
#define WS_SYSMENU                    0x00080000L
#define WS_CAPTION                    0x00C00000L
#define WS_MINIMIZEBOX                0x00020000L
#define WS_EX_DLGMODALFRAME           0x00000001L
#define WS_EX_STATICEDGE              0x00020000L
#define ES_MULTILINE                  0x0004L
#define ES_AUTOVSCROLL                0x0040L
#define ES_AUTOHSCROLL                0x0080L
#define ES_WANTRETURN                 0x1000L
#define SS_LEFT                       0x00000000L
#define SS_CENTER                     0x00000001L
#define SS_RIGHT                      0x00000002L
#define BS_PUSHBUTTON                 0x00000000L
#define BS_DEFPUSHBUTTON              0x00000001L
#define BN_CLICKED                    0
#define BM_SETSTYLE                   0x00F4
#define EM_SETSEL                     0x00B1
#define EM_REPLACESEL                 0x00C2
#define WM_CREATE                     0x0001
#define WM_DESTROY                    0x0002
#define WM_CLOSE                      0x0010
#define WM_QUIT                       0x0012
#define WM_SETFONT                    0x0030
#define WM_KEYDOWN                    0x0100
#define WM_COMMAND                    0x0111
#define WM_CTLCOLORSTATIC             0x0138
#define WM_APP                        0x8000
#define CS_VREDRAW                    0x0001
#define CS_HREDRAW                    0x0002
#define SW_SHOW                       5
#define SWP_NOSIZE                    0x0001
#define SWP_NOMOVE                    0x0002
#define SWP_NOZORDER                  0x0004
#define SWP_NOACTIVATE                0x0010
#define SWP_FRAMECHANGED              0x0020
#define SWP_NOCOPYBITS                0x0100
#define SWP_DRAWFRAME                 SWP_FRAMECHANGED
#define GWL_STYLE                     (-16)
#define SM_CXSCREEN                   0
#define SM_CYSCREEN                   1
#define COLOR_WINDOW                  5
#define VK_TAB                        0x09
#define VK_RETURN                     0x0D
#define VK_ESCAPE                     0x1B
#define FW_NORMAL                     400
#define OUT_DEFAULT_PRECIS            0
#define CLIP_DEFAULT_PRECIS           0
#define DEFAULT_QUALITY               0
#define DEFAULT_PITCH                 0
#define DEFAULT_CHARSET               1
#define RGB(r, g, b) (((COLORREF)(BYTE)(r)) | ((COLORREF)(BYTE)(g) << 8) | ((COLORREF)(BYTE)(b) << 16))
#define MAKEINTRESOURCEW(i) ((LPWSTR)((ULONG_PTR)((WORD)(i))))
#define IDC_ARROW MAKEINTRESOURCEW(32512)
#ifndef LOWORD
#define LOWORD(value) ((WORD)((DWORD_PTR)(value) & 0xFFFF))
#endif
#ifndef HIWORD
#define HIWORD(value) ((WORD)(((DWORD_PTR)(value) >> 16) & 0xFFFF))
#endif
#ifndef MAKELPARAM
#define MAKELPARAM(low, high) ((LPARAM)(DWORD)(((WORD)(((DWORD_PTR)(low)) & 0xFFFF)) | ((DWORD)((WORD)(((DWORD_PTR)(high)) & 0xFFFF)) << 16)))
#endif

extern "C" int WINAPI GetWindowTextLengthW(HWND hWnd);
extern "C" int WINAPI GetWindowTextW(HWND hWnd, LPWSTR lpString, int nMaxCount);
extern "C" LRESULT WINAPI SendMessageW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
extern "C" BOOL WINAPI PostMessageW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
extern "C" LONG_PTR WINAPI GetWindowLongPtrW(HWND hWnd, int nIndex);
extern "C" LONG_PTR WINAPI SetWindowLongPtrW(HWND hWnd, int nIndex, LONG_PTR dwNewLong);
extern "C" BOOL WINAPI SetWindowPos(HWND hWnd, HWND hWndInsertAfter, int X, int Y, int cx, int cy, UINT uFlags);
extern "C" HBRUSH WINAPI CreateSolidBrush(COLORREF color);
extern "C" COLORREF WINAPI SetTextColor(HDC hdc, COLORREF color);
extern "C" COLORREF WINAPI SetBkColor(HDC hdc, COLORREF color);
extern "C" HFONT WINAPI CreateFontIndirectW(const LOGFONTW *lplf);
extern "C" BOOL WINAPI DeleteObject(HGDIOBJ ho);
extern "C" BOOL WINAPI GetClientRect(HWND hWnd, LPRECT lpRect);
extern "C" BOOL WINAPI GetWindowRect(HWND hWnd, LPRECT lpRect);
extern "C" HWND WINAPI CreateWindowExW(DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam);
extern "C" HWND WINAPI SetFocus(HWND hWnd);
extern "C" HWND WINAPI GetFocus(void);
extern "C" BOOL WINAPI DestroyWindow(HWND hWnd);
extern "C" LRESULT WINAPI DefWindowProcW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
extern "C" BOOL WINAPI GetClassInfoExW(HINSTANCE hInstance, LPCWSTR lpszClass, WNDCLASSEXW *lpwcx);
extern "C" HCURSOR WINAPI LoadCursorW(HINSTANCE hInstance, LPCWSTR lpCursorName);
extern "C" ATOM WINAPI RegisterClassExW(const WNDCLASSEXW *lpwcx);
extern "C" HWND WINAPI GetActiveWindow(void);
extern "C" HWND WINAPI GetForegroundWindow(void);
extern "C" int WINAPI GetSystemMetrics(int nIndex);
extern "C" BOOL WINAPI AdjustWindowRect(LPRECT lpRect, DWORD dwStyle, BOOL bMenu);
extern "C" BOOL WINAPI SetWindowTextW(HWND hWnd, LPCWSTR lpString);
extern "C" BOOL WINAPI ShowWindow(HWND hWnd, int nCmdShow);
extern "C" BOOL WINAPI UpdateWindow(HWND hWnd);
extern "C" BOOL WINAPI SetForegroundWindow(HWND hWnd);
extern "C" BOOL WINAPI GetMessageW(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax);
extern "C" BOOL WINAPI TranslateMessage(const MSG *lpMsg);
extern "C" LRESULT WINAPI DispatchMessageW(const MSG *lpMsg);
extern "C" BOOL WINAPI IsChild(HWND hWndParent, HWND hWnd);
extern "C" void WINAPI PostQuitMessage(int nExitCode);
extern "C" LPWSTR WINAPI lstrcpyW(LPWSTR lpString1, LPCWSTR lpString2);
extern "C" HMODULE WINAPI GetModuleHandleW(LPCWSTR lpModuleName);

#define GetModuleHandle     GetModuleHandleW
#define CreateWindowEx      CreateWindowExW
#define GetWindowTextLength GetWindowTextLengthW
#define GetWindowText       GetWindowTextW
#define GetWindowLongPtr    GetWindowLongPtrW
#define SetWindowLongPtr    SetWindowLongPtrW
#define SendMessage         SendMessageW
#define PostMessage         PostMessageW
#define DefWindowProc       DefWindowProcW
#define GetClassInfoEx      GetClassInfoExW
#define LoadCursor          LoadCursorW
#define RegisterClassEx     RegisterClassExW
#define SetWindowText       SetWindowTextW
#define GetMessage          GetMessageW
#define DispatchMessage     DispatchMessageW
#define CreateFontIndirect  CreateFontIndirectW
#define lstrcpy             lstrcpyW

#endif // _WINDOWS_

// CL supplies its own lean Win32 surface and defines `_WINDOWS_` before this
// bridge is included.  That surface has WIN32_FIND_DATAW but omits the ANSI
// directory record and FindNextFileA, while cprime's header-only dirent.h uses
// the A calls and reads the byte-oriented record.  Provide exactly that missing
// surface here; the primitive spellings keep it independent of whether the CL
// surface declared DWORD and friends first.
#ifndef CPRIME_WIN32_FIND_DATAA_DEFINED
#define CPRIME_WIN32_FIND_DATAA_DEFINED 1
typedef struct {
  unsigned long dwFileAttributes;
  unsigned long ftCreationTime[2];
  unsigned long ftLastAccessTime[2];
  unsigned long ftLastWriteTime[2];
  unsigned long nFileSizeHigh;
  unsigned long nFileSizeLow;
  unsigned long dwReserved0;
  unsigned long dwReserved1;
  char cFileName[260];
  char cAlternateFileName[14];
} WIN32_FIND_DATAA;
#endif

extern "C" HANDLE FindFirstFileA(const char*, WIN32_FIND_DATAA*);
extern "C" BOOL FindNextFileA(HANDLE, WIN32_FIND_DATAA*);

typedef void* HGLOBAL;
#define CF_UNICODETEXT 13
#define GMEM_MOVEABLE 0x0002

extern "C" int OpenClipboard(void*);
extern "C" int CloseClipboard(void);
extern "C" int EmptyClipboard(void);
extern "C" void* GetClipboardData(unsigned int);
extern "C" void* SetClipboardData(unsigned int, void*);
extern "C" void* GlobalAlloc(unsigned int, unsigned long long);
extern "C" void* GlobalLock(void*);
extern "C" int GlobalUnlock(void*);
extern "C" void* GlobalFree(void*);

#endif
