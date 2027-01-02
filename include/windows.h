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
#include <guiddef.h>

typedef unsigned long DWORD;
typedef unsigned long ULONG;
typedef int LONG;
typedef int BOOL;
typedef int WINBOOL;
typedef long HRESULT;
typedef unsigned int UINT;
typedef unsigned short WORD;
typedef unsigned short USHORT;
typedef short SHORT;
typedef unsigned char BYTE;
typedef char CHAR;
typedef wchar_t WCHAR;
typedef unsigned long long ULONG_PTR;
typedef unsigned long long DWORD_PTR;
typedef unsigned long long SIZE_T;
typedef unsigned long long DWORDLONG;
typedef unsigned long long DWORD64;
typedef long long LONGLONG;
typedef unsigned long long ULONGLONG;
typedef long long LONG64;
typedef unsigned long long ULONG64;
typedef long LONG32;
typedef unsigned long ULONG32;
typedef long long LPARAM;
typedef void* HANDLE;
typedef void* LPVOID;
typedef void* PVOID;
typedef void* HMONITOR;
typedef void* HMODULE;
typedef void* HINSTANCE;
typedef void* HWND;
typedef void* HIMC;
typedef void* HDC;
typedef void* HGDIOBJ;
typedef void* HKEY;
typedef unsigned long REGSAM;
typedef HKEY* PHKEY;
typedef void* HLOCAL;
typedef void* FARPROC;
typedef void* LPPROC_THREAD_ATTRIBUTE_LIST;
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
#ifndef _FILETIME_
#define _FILETIME_
typedef struct _FILETIME {
  DWORD dwLowDateTime;
  DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;
#endif
#ifndef CPRIME_WIN32_FIND_DATAA_DEFINED
#define CPRIME_WIN32_FIND_DATAA_DEFINED 1
typedef struct {
  DWORD dwFileAttributes;
  FILETIME ftCreationTime;
  FILETIME ftLastAccessTime;
  FILETIME ftLastWriteTime;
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
  FILETIME ftCreationTime;
  FILETIME ftLastAccessTime;
  FILETIME ftLastWriteTime;
  DWORD nFileSizeHigh;
  DWORD nFileSizeLow;
  DWORD dwReserved0;
  DWORD dwReserved1;
  wchar_t cFileName[260];
  wchar_t cAlternateFileName[14];
} WIN32_FIND_DATAW;
typedef unsigned long (*LPTHREAD_START_ROUTINE)(void*);

// The Windows x64 unwind ABI.  CONTEXT has a fixed public layout; these
// padding spans place Rip/Rbp/R12-R15 at the offsets used by RtlCaptureContext
// and RtlVirtualUnwind.
#define NTAPI
#define NTSYSAPI
#define DECLSPEC_ALIGN(x) alignas(x)
typedef struct _RUNTIME_FUNCTION {
  DWORD BeginAddress;
  DWORD EndAddress;
  DWORD UnwindInfoAddress;
} RUNTIME_FUNCTION, *PRUNTIME_FUNCTION;
typedef struct _EXCEPTION_RECORD EXCEPTION_RECORD;
typedef struct _NONVOLATILE_CONTEXT_POINTERS NONVOLATILE_CONTEXT_POINTERS,
    *PKNONVOLATILE_CONTEXT_POINTERS;
typedef struct _CONTEXT {
  DWORD64 P1Home, P2Home, P3Home, P4Home, P5Home, P6Home;
  DWORD ContextFlags, MxCsr;
  unsigned short SegCs, SegDs, SegEs, SegFs, SegGs, SegSs;
  DWORD EFlags;
  DWORD64 Dr0, Dr1, Dr2, Dr3, Dr6, Dr7;
  DWORD64 Rax, Rcx, Rdx, Rbx, Rsp, Rbp, Rsi, Rdi;
  DWORD64 R8, R9, R10, R11, R12, R13, R14, R15;
  DWORD64 Rip;
  unsigned char FltSave[512];
  unsigned char VectorRegister[416];
  DWORD64 VectorControl;
  DWORD64 LastBranchToRip, LastBranchFromRip;
  DWORD64 LastExceptionToRip, LastExceptionFromRip;
} CONTEXT, *PCONTEXT;
typedef DWORD64 *PDWORD64;
typedef long EXCEPTION_DISPOSITION;
typedef EXCEPTION_DISPOSITION (*PEXCEPTION_ROUTINE)(
    EXCEPTION_RECORD *, void *, CONTEXT *, void *);
extern "C" void NTAPI RtlCaptureContext(PCONTEXT);
extern "C" PRUNTIME_FUNCTION NTAPI RtlLookupFunctionEntry(
    DWORD64, PDWORD64, PVOID *);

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
#define WAIT_TIMEOUT 258
#define WAIT_FAILED ((DWORD)0xFFFFFFFFUL)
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
#define PROCESS_SET_QUOTA 0x0100
#define PROCESS_TERMINATE 0x0001
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000
#define SYNCHRONIZE 0x00100000UL
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(long long)-1)
#define INVALID_FILE_ATTRIBUTES ((DWORD)0xFFFFFFFFUL)
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010UL
#define FILE_ATTRIBUTE_NORMAL 0x00000080UL
#define FILE_ATTRIBUTE_READONLY 0x00000001UL
#define FILE_ATTRIBUTE_HIDDEN 0x00000002UL
#define FILE_ATTRIBUTE_SYSTEM 0x00000004UL
#define FILE_ATTRIBUTE_ARCHIVE 0x00000020UL
#define FILE_ATTRIBUTE_TEMPORARY 0x00000100UL
#define FILE_ATTRIBUTE_REPARSE_POINT 0x00000400UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL
#define FILE_SHARE_DELETE 0x00000004UL
#define FILE_APPEND_DATA 0x00000004UL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define GENERIC_EXECUTE 0x20000000UL
#define GENERIC_ALL 0x10000000UL
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define CREATE_NEW_CONSOLE 0x00000010UL
#define CREATE_NEW_PROCESS_GROUP 0x00000200UL
#define CREATE_NO_WINDOW 0x08000000UL
#define CREATE_SUSPENDED 0x00000004UL
#define DETACHED_PROCESS 0x00000008UL
#define CREATE_NEW_CONSOLE 0x00000010UL
#define CREATE_UNICODE_ENVIRONMENT 0x00000400UL
#define MOVEFILE_REPLACE_EXISTING 0x00000001UL
#define MOVEFILE_WRITE_THROUGH 0x00000008UL
#define EXTENDED_STARTUPINFO_PRESENT 0x00080000UL
#define STARTF_USESHOWWINDOW 0x00000001UL
#define STARTF_USESTDHANDLES 0x00000100UL
#define PROC_THREAD_ATTRIBUTE_HANDLE_LIST 0x00020002UL
#define JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE 0x00002000UL
#define JobObjectExtendedLimitInformation 9
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_NOACCESS 0x01
#define MEM_COMMIT 0x00001000UL
#define MEM_RESERVE 0x00002000UL
#define MEM_RELEASE 0x00008000UL
#define ES_AWAYMODE_REQUIRED 0x00000040L
#define FILE_MAP_READ 0x0004
#define FILE_MAP_WRITE 0x0002
#define INFINITE 0xFFFFFFFFUL
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_NO_MORE_FILES 18
#define ERROR_SHARING_VIOLATION 32
#define ERROR_FILE_EXISTS 80
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_ALREADY_EXISTS 183
#define ERROR_MORE_DATA 234
#define STILL_ACTIVE 259
#define PROV_RSA_FULL 1
#define CRYPT_VERIFYCONTEXT 0xF0000000
#define HANDLE_FLAG_INHERIT 0x00000001UL
#define CP_ACP 0
#define CP_UTF8 65001
#define MB_ERR_INVALID_CHARS 0x00000008
#define WC_ERR_INVALID_CHARS 0x00000080

#ifndef _FILETIME_
#define _FILETIME_
typedef struct _FILETIME {
  DWORD dwLowDateTime;
  DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;
#endif

#ifndef _RTL_CRITICAL_SECTION_
#define _RTL_CRITICAL_SECTION_
typedef struct _CRITICAL_SECTION {
  void *DebugInfo;
  long LockCount;
  long RecursionCount;
  void *OwningThread;
  void *LockSemaphore;
  unsigned long long SpinCount;
} CRITICAL_SECTION, *PCRITICAL_SECTION, *LPCRITICAL_SECTION;
#endif

typedef union _INIT_ONCE {
  PVOID Ptr;
} INIT_ONCE, *PINIT_ONCE, *LPINIT_ONCE;
#define INIT_ONCE_STATIC_INIT {0}

typedef struct _SRWLOCK {
  PVOID Ptr;
} SRWLOCK, *PSRWLOCK;
#define SRWLOCK_INIT {0}

typedef struct _CONDITION_VARIABLE {
  PVOID Ptr;
} CONDITION_VARIABLE, *PCONDITION_VARIABLE;
#define CONDITION_VARIABLE_INIT {0}

#ifndef _LARGE_INTEGER_DEFINED
#define _LARGE_INTEGER_DEFINED
typedef union _LARGE_INTEGER {
  struct {
    DWORD LowPart;
    long HighPart;
  };
  LONGLONG QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;
typedef union _ULARGE_INTEGER {
  struct {
    DWORD LowPart;
    DWORD HighPart;
  };
  ULONGLONG QuadPart;
} ULARGE_INTEGER, *PULARGE_INTEGER;
#endif

typedef struct _SYSTEMTIME {
  WORD wYear;
  WORD wMonth;
  WORD wDayOfWeek;
  WORD wDay;
  WORD wHour;
  WORD wMinute;
  WORD wSecond;
  WORD wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME;

typedef struct _WIN32_FILE_ATTRIBUTE_DATA {
  DWORD dwFileAttributes;
  FILETIME ftCreationTime;
  FILETIME ftLastAccessTime;
  FILETIME ftLastWriteTime;
  DWORD nFileSizeHigh;
  DWORD nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA, *LPWIN32_FILE_ATTRIBUTE_DATA;

typedef enum _GET_FILEEX_INFO_LEVELS {
  GetFileExInfoStandard = 0,
  GetFileExMaxInfoLevel = 1
} GET_FILEEX_INFO_LEVELS;

typedef struct _SYSTEM_INFO {
  DWORD dwOemId;
  DWORD dwPageSize;
  LPVOID lpMinimumApplicationAddress;
  LPVOID lpMaximumApplicationAddress;
  DWORD_PTR dwActiveProcessorMask;
  DWORD dwNumberOfProcessors;
  DWORD dwProcessorType;
  DWORD dwAllocationGranularity;
  WORD wProcessorLevel;
  WORD wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;

typedef struct _SECURITY_ATTRIBUTES {
  DWORD nLength;
  LPVOID lpSecurityDescriptor;
  BOOL bInheritHandle;
} SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;

typedef struct _STARTUPINFOA {
  DWORD cb;
  LPSTR lpReserved;
  LPSTR lpDesktop;
  LPSTR lpTitle;
  DWORD dwX;
  DWORD dwY;
  DWORD dwXSize;
  DWORD dwYSize;
  DWORD dwXCountChars;
  DWORD dwYCountChars;
  DWORD dwFillAttribute;
  DWORD dwFlags;
  WORD wShowWindow;
  WORD cbReserved2;
  LPBYTE lpReserved2;
  HANDLE hStdInput;
  HANDLE hStdOutput;
  HANDLE hStdError;
} STARTUPINFOA, *LPSTARTUPINFOA;

typedef struct _STARTUPINFOW {
  DWORD cb;
  LPWSTR lpReserved;
  LPWSTR lpDesktop;
  LPWSTR lpTitle;
  DWORD dwX;
  DWORD dwY;
  DWORD dwXSize;
  DWORD dwYSize;
  DWORD dwXCountChars;
  DWORD dwYCountChars;
  DWORD dwFillAttribute;
  DWORD dwFlags;
  WORD wShowWindow;
  WORD cbReserved2;
  LPBYTE lpReserved2;
  HANDLE hStdInput;
  HANDLE hStdOutput;
  HANDLE hStdError;
} STARTUPINFOW, *LPSTARTUPINFOW;
typedef STARTUPINFOA STARTUPINFO;

typedef struct _PROCESS_INFORMATION {
  HANDLE hProcess;
  HANDLE hThread;
  DWORD dwProcessId;
  DWORD dwThreadId;
} PROCESS_INFORMATION, *PPROCESS_INFORMATION, *LPPROCESS_INFORMATION;

typedef struct _STARTUPINFOEXA {
  STARTUPINFOA StartupInfo;
  LPPROC_THREAD_ATTRIBUTE_LIST lpAttributeList;
} STARTUPINFOEXA, *LPSTARTUPINFOEXA;

typedef struct _STARTUPINFOEXW {
  STARTUPINFOW StartupInfo;
  LPPROC_THREAD_ATTRIBUTE_LIST lpAttributeList;
} STARTUPINFOEXW, *LPSTARTUPINFOEXW;

typedef struct _IO_COUNTERS {
  ULONGLONG ReadOperationCount;
  ULONGLONG WriteOperationCount;
  ULONGLONG OtherOperationCount;
  ULONGLONG ReadTransferCount;
  ULONGLONG WriteTransferCount;
  ULONGLONG OtherTransferCount;
} IO_COUNTERS, *PIO_COUNTERS;

typedef struct _JOBOBJECT_BASIC_LIMIT_INFORMATION {
  LARGE_INTEGER PerProcessUserTimeLimit;
  LARGE_INTEGER PerJobUserTimeLimit;
  DWORD LimitFlags;
  SIZE_T MinimumWorkingSetSize;
  SIZE_T MaximumWorkingSetSize;
  DWORD ActiveProcessLimit;
  ULONG_PTR Affinity;
  DWORD PriorityClass;
  DWORD SchedulingClass;
} JOBOBJECT_BASIC_LIMIT_INFORMATION, *PJOBOBJECT_BASIC_LIMIT_INFORMATION;

typedef struct _JOBOBJECT_EXTENDED_LIMIT_INFORMATION {
  JOBOBJECT_BASIC_LIMIT_INFORMATION BasicLimitInformation;
  IO_COUNTERS IoInfo;
  SIZE_T ProcessMemoryLimit;
  SIZE_T JobMemoryLimit;
  SIZE_T PeakProcessMemoryUsed;
  SIZE_T PeakJobMemoryUsed;
} JOBOBJECT_EXTENDED_LIMIT_INFORMATION,
  *PJOBOBJECT_EXTENDED_LIMIT_INFORMATION;

extern "C" HANDLE CreateThread(void*, unsigned long long,
                               LPTHREAD_START_ROUTINE, LPVOID,
                               DWORD, DWORD*);
extern "C" void InitializeCriticalSection(CRITICAL_SECTION*);
extern "C" void DeleteCriticalSection(CRITICAL_SECTION*);
extern "C" void EnterCriticalSection(CRITICAL_SECTION*);
extern "C" void LeaveCriticalSection(CRITICAL_SECTION*);
extern "C" BOOL TryEnterCriticalSection(CRITICAL_SECTION*);
extern "C" void InitializeSRWLock(SRWLOCK*);
extern "C" void AcquireSRWLockExclusive(SRWLOCK*);
extern "C" void ReleaseSRWLockExclusive(SRWLOCK*);
extern "C" void AcquireSRWLockShared(SRWLOCK*);
extern "C" void ReleaseSRWLockShared(SRWLOCK*);
extern "C" void InitializeConditionVariable(CONDITION_VARIABLE*);
extern "C" BOOL SleepConditionVariableCS(CONDITION_VARIABLE*, CRITICAL_SECTION*,
                                          DWORD);
extern "C" void WakeConditionVariable(CONDITION_VARIABLE*);
extern "C" void WakeAllConditionVariable(CONDITION_VARIABLE*);
typedef BOOL (*PINIT_ONCE_FN)(PINIT_ONCE, PVOID, PVOID*);
extern "C" BOOL InitOnceExecuteOnce(PINIT_ONCE, PINIT_ONCE_FN, PVOID, PVOID*);
extern "C" DWORD WaitForSingleObject(HANDLE, DWORD);
extern "C" DWORD WaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD);
extern "C" HANDLE CreateEventA(void*, BOOL, BOOL, const char*);
extern "C" BOOL SetEvent(HANDLE);
extern "C" BOOL GetExitCodeThread(HANDLE, DWORD*);
extern "C" int CloseHandle(HANDLE);
extern "C" LPWSTR WINAPI GetCommandLineW(void);
extern "C" PVOID WINAPI LocalFree(HLOCAL memory);
extern "C" void Sleep(DWORD);
extern "C" DWORD GetLastError(void);
extern "C" void ExitProcess(UINT);
extern "C" DWORD GetCurrentThreadId(void);
extern "C" BOOL QueryPerformanceCounter(LARGE_INTEGER*);
extern "C" BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
extern "C" DWORD GetTickCount(void);
extern "C" unsigned long long GetTickCount64(void);
extern "C" void GetSystemTimeAsFileTime(FILETIME*);
extern "C" void GetSystemTimePreciseAsFileTime(FILETIME*);
extern "C" void GetLocalTime(SYSTEMTIME*);
extern "C" BOOL FileTimeToSystemTime(const FILETIME*, SYSTEMTIME*);
extern "C" void GetSystemInfo(SYSTEM_INFO*);
extern "C" void* VirtualAlloc(void*, unsigned long long, unsigned long, unsigned long);
extern "C" int VirtualFree(void*, unsigned long long, unsigned long);
extern "C" int VirtualProtect(void*, unsigned long long, unsigned long, unsigned long*);
extern "C" HANDLE OpenProcess(DWORD, BOOL, DWORD);
extern "C" DWORD GetCurrentProcessId(void);
extern "C" USHORT CaptureStackBackTrace(DWORD FramesToSkip, DWORD FramesToCapture,
                                         void **BackTrace, DWORD *BackTraceHash);
extern "C" DWORD GetCurrentDirectoryA(DWORD, char*);
extern "C" DWORD GetCurrentDirectoryW(DWORD, wchar_t*);
extern "C" BOOL SetCurrentDirectoryA(const char*);
extern "C" BOOL SetHandleInformation(HANDLE, DWORD, DWORD);
extern "C" int MultiByteToWideChar(UINT, DWORD, const char*, int,
                                   wchar_t*, int);
extern "C" int WideCharToMultiByte(UINT, DWORD, const wchar_t*, int,
                                   char*, int, const char*, BOOL*);
extern "C" LONG CompareFileTime(const FILETIME*, const FILETIME*);
extern "C" DWORD GetFileAttributesA(const char*);
extern "C" DWORD GetFileAttributesW(const wchar_t*);
extern "C" BOOL GetFileAttributesExA(const char*, GET_FILEEX_INFO_LEVELS,
                                     void*);
extern "C" BOOL SetFileAttributesA(const char*, DWORD);
extern "C" HANDLE CreateFileA(const char*, DWORD, DWORD, void*, DWORD,
                              DWORD, HANDLE);
extern "C" HANDLE CreateFileW(const wchar_t*, DWORD, DWORD, void*, DWORD,
                              DWORD, HANDLE);
extern "C" BOOL GetFileSizeEx(HANDLE, LARGE_INTEGER*);
extern "C" HANDLE CreateFileMappingA(HANDLE, void*, DWORD, DWORD, DWORD,
                                     const char*);
extern "C" void* MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, SIZE_T);
extern "C" BOOL UnmapViewOfFile(const void*);
extern "C" BOOL ReadFile(HANDLE, void*, DWORD, DWORD*, void*);
extern "C" BOOL WriteFile(HANDLE, const void*, DWORD, DWORD*, void*);
extern "C" BOOL SetFilePointerEx(HANDLE, LARGE_INTEGER, LARGE_INTEGER*,
                                 DWORD);
extern "C" BOOL CreatePipe(HANDLE*, HANDLE*, SECURITY_ATTRIBUTES*, DWORD);
extern "C" BOOL CreateProcessA(LPCSTR application, LPSTR command_line,
                               LPVOID process_attributes,
                               LPVOID thread_attributes, BOOL inherit_handles,
                               DWORD creation_flags, LPVOID environment,
                               LPCSTR current_directory,
                               STARTUPINFOA *startup_info,
                               PROCESS_INFORMATION *process_info);
extern "C" BOOL CreateProcessW(LPCWSTR application, LPWSTR command_line,
                               LPVOID process_attributes,
                               LPVOID thread_attributes, BOOL inherit_handles,
                               DWORD creation_flags, LPVOID environment,
                               LPCWSTR current_directory,
                               STARTUPINFOW *startup_info,
                               PROCESS_INFORMATION *process_info);
extern "C" BOOL WINAPI InitializeProcThreadAttributeList(
    LPPROC_THREAD_ATTRIBUTE_LIST attribute_list, DWORD count, DWORD flags,
    SIZE_T *size);
extern "C" BOOL WINAPI UpdateProcThreadAttribute(
    LPPROC_THREAD_ATTRIBUTE_LIST attribute_list, DWORD flags,
    DWORD_PTR attribute, PVOID value, SIZE_T size, PVOID previous,
    SIZE_T *return_size);
extern "C" void WINAPI DeleteProcThreadAttributeList(
    LPPROC_THREAD_ATTRIBUTE_LIST attribute_list);
extern "C" HANDLE WINAPI CreateJobObjectA(LPSECURITY_ATTRIBUTES attributes,
                                           LPCSTR name);
extern "C" HANDLE WINAPI CreateJobObjectW(LPSECURITY_ATTRIBUTES attributes,
                                           LPCWSTR name);
extern "C" BOOL WINAPI SetInformationJobObject(HANDLE job, int info_class,
                                                LPVOID info, DWORD length);
extern "C" BOOL WINAPI AssignProcessToJobObject(HANDLE job, HANDLE process);
extern "C" HRESULT WINAPI CoCreateGuid(GUID *guid);
extern "C" LONG WINAPI RegOpenKeyExW(HKEY key, LPCWSTR subkey, DWORD options,
                                     REGSAM access, PHKEY result);
extern "C" LONG WINAPI RegQueryValueExW(HKEY key, LPCWSTR value_name,
                                        DWORD *reserved, DWORD *value_type,
                                        BYTE *data, DWORD *data_size);
extern "C" LONG WINAPI RegCloseKey(HKEY key);
#define HKEY_LOCAL_MACHINE ((HKEY)(LONG_PTR)(LONG)0x80000002)
#define HKEY_CURRENT_USER ((HKEY)(LONG_PTR)(LONG)0x80000001)
#define KEY_READ 0x20019UL
#define KEY_WRITE 0x20006UL
#define ERROR_SUCCESS 0L
extern "C" BOOL GetExitCodeProcess(HANDLE process, DWORD *exit_code);
extern "C" BOOL TerminateProcess(HANDLE process, UINT exit_code);
extern "C" HANDLE GetCurrentProcess(void);
extern "C" HANDLE GetCurrentThread(void);
extern "C" HANDLE CreateMutexA(SECURITY_ATTRIBUTES*, BOOL initial_owner,
                               LPCSTR name);
extern "C" BOOL ReleaseMutex(HANDLE mutex);
extern "C" BOOL GetFileTime(HANDLE, FILETIME*, FILETIME*, FILETIME*);
extern "C" BOOL CopyFileA(const char*, const char*, BOOL);
extern "C" BOOL MoveFileA(const char*, const char*);
extern "C" BOOL MoveFileExA(const char*, const char*, DWORD);
extern "C" BOOL DeleteFileA(const char*);
extern "C" BOOL CreateDirectoryA(const char*, void*);
extern "C" BOOL RemoveDirectoryA(const char*);
extern "C" DWORD GetFullPathNameA(const char*, DWORD, char*, char**);
extern "C" DWORD WINAPI GetFullPathNameW(LPCWSTR, DWORD, LPWSTR, LPWSTR*);
extern "C" DWORD GetModuleFileNameA(HMODULE, char*, DWORD);
extern "C" DWORD GetModuleFileNameW(HMODULE, wchar_t*, DWORD);
extern "C" DWORD GetEnvironmentVariableA(const char*, char*, DWORD);
extern "C" BOOL SetEnvironmentVariableA(const char*, const char*);
extern "C" DWORD GetTempPathA(DWORD, char*);
extern "C" DWORD GetTempFileNameA(const char*, const char*, UINT, char*);
extern "C" DWORD SearchPathA(const char*, const char*, const char*, DWORD,
                             char*, char**);
extern "C" BOOL EnumProcesses(DWORD*, DWORD, DWORD*);
extern "C" BOOL EnumProcessModules(HANDLE, HMODULE*, DWORD, DWORD*);
extern "C" DWORD GetModuleBaseNameA(HANDLE, HMODULE, char*, DWORD);
extern "C" DWORD GetModuleBaseNameW(HANDLE, HMODULE, wchar_t*, DWORD);
extern "C" HANDLE FindFirstFileW(const wchar_t*, WIN32_FIND_DATAW*);
extern "C" BOOL FindNextFileW(HANDLE, WIN32_FIND_DATAW*);
extern "C" BOOL FindClose(HANDLE);

static LONG __cprime_interlocked_increment(volatile LONG *ptr) {
  return (LONG)__atomic_add_fetch(ptr, 1, 5);
}
static LONG __cprime_interlocked_decrement(volatile LONG *ptr) {
  return (LONG)__atomic_sub_fetch(ptr, 1, 5);
}
static LONG __cprime_interlocked_exchange(volatile LONG *ptr, LONG value) {
  return (LONG)__atomic_exchange_n(ptr, value, 5);
}
static LONG __cprime_interlocked_compare_exchange(volatile LONG *ptr,
                                                   LONG exchange,
                                                   LONG comparand) {
  LONG expected = comparand;
  (void)__atomic_compare_exchange_n(ptr, &expected, exchange, 0, 5, 5);
  return expected;
}
static LONGLONG __cprime_interlocked_exchange_add64(volatile LONGLONG *ptr,
                                                     LONGLONG value) {
  return (LONGLONG)__atomic_fetch_add(ptr, value, 5);
}
static LONGLONG __cprime_interlocked_compare_exchange64(volatile LONGLONG *ptr,
                                                         LONGLONG exchange,
                                                         LONGLONG comparand) {
  LONGLONG expected = comparand;
  (void)__atomic_compare_exchange_n(ptr, &expected, exchange, 0, 5, 5);
  return expected;
}

#define InterlockedIncrement(ptr) \
  __cprime_interlocked_increment((volatile LONG *)(ptr))
#define InterlockedDecrement(ptr) \
  __cprime_interlocked_decrement((volatile LONG *)(ptr))
#define InterlockedExchange(ptr, value) \
  __cprime_interlocked_exchange((volatile LONG *)(ptr), (LONG)(value))
#define InterlockedCompareExchange(ptr, exchange, comparand) \
  __cprime_interlocked_compare_exchange((volatile LONG *)(ptr), \
                                        (LONG)(exchange), (LONG)(comparand))
#define InterlockedExchangeAdd64(ptr, value) \
  __cprime_interlocked_exchange_add64((volatile LONGLONG *)(ptr), \
                                      (LONGLONG)(value))
#define InterlockedCompareExchange64(ptr, exchange, comparand) \
  __cprime_interlocked_compare_exchange64((volatile LONGLONG *)(ptr), \
                                          (LONGLONG)(exchange), \
                                          (LONGLONG)(comparand))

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
#define STD_INPUT_HANDLE ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE ((DWORD)-12)
extern "C" HANDLE WINAPI GetStdHandle(DWORD which);

#ifndef ZeroMemory
#define ZeroMemory(destination, length) memset((destination), 0, (length))
#define CopyMemory(destination, source, length) \
  memcpy((destination), (source), (length))
#define MoveMemory(destination, source, length) \
  memmove((destination), (source), (length))
#define FillMemory(destination, length, fill) \
  memset((destination), (fill), (length))
#endif
typedef long long INT_PTR;
typedef unsigned long long UINT_PTR;
typedef unsigned long COLORREF;
typedef unsigned short ATOM;
typedef void* HFONT;
typedef void* HBRUSH;
typedef void* HBITMAP;
typedef void* HPALETTE;
typedef void* HICON;
typedef void* HMENU;
typedef HICON HCURSOR;

typedef struct tagPOINT { LONG x; LONG y; } POINT;
typedef struct tagRECT { LONG left; LONG top; LONG right; LONG bottom; } RECT, *LPRECT;
typedef struct tagCOMPOSITIONFORM {
  DWORD dwStyle;
  POINT ptCurrentPos;
  RECT rcArea;
} COMPOSITIONFORM, *LPCOMPOSITIONFORM;
typedef struct tagCANDIDATEFORM {
  DWORD dwIndex;
  DWORD dwStyle;
  POINT ptCurrentPos;
  RECT rcArea;
} CANDIDATEFORM, *LPCANDIDATEFORM;
extern "C" HIMC WINAPI ImmCreateContext(void);
extern "C" BOOL WINAPI ImmDestroyContext(HIMC context);
extern "C" HIMC WINAPI ImmAssociateContext(HWND window, HIMC context);
typedef struct _COORD { SHORT X; SHORT Y; } COORD;
typedef struct _SMALL_RECT {
  SHORT Left;
  SHORT Top;
  SHORT Right;
  SHORT Bottom;
} SMALL_RECT, *PSMALL_RECT;
typedef struct _CONSOLE_SCREEN_BUFFER_INFO {
  COORD dwSize;
  COORD dwCursorPosition;
  WORD wAttributes;
  SMALL_RECT srWindow;
  COORD dwMaximumWindowSize;
} CONSOLE_SCREEN_BUFFER_INFO, *PCONSOLE_SCREEN_BUFFER_INFO;
typedef struct _KEY_EVENT_RECORD {
  BOOL bKeyDown;
  WORD wRepeatCount;
  WORD wVirtualKeyCode;
  WORD wVirtualScanCode;
  union {
    WCHAR UnicodeChar;
    CHAR AsciiChar;
  } uChar;
  DWORD dwControlKeyState;
} KEY_EVENT_RECORD, *PKEY_EVENT_RECORD;
typedef struct _INPUT_RECORD {
  WORD EventType;
  union {
    KEY_EVENT_RECORD KeyEvent;
    DWORD padding[4];
  } Event;
} INPUT_RECORD, *PINPUT_RECORD;
#define KEY_EVENT 0x0001
// The public DEVMODEW layout used by the display-mode enumeration API.  The
// printer/display field union occupies the same sixteen bytes; spelling the
// display arm directly keeps the offsets identical without an anonymous union.
typedef struct _DEVMODEW {
  WCHAR dmDeviceName[32];
  WORD dmSpecVersion;
  WORD dmDriverVersion;
  WORD dmSize;
  WORD dmDriverExtra;
  DWORD dmFields;
  LONG dmPositionX;
  LONG dmPositionY;
  DWORD dmDisplayOrientation;
  DWORD dmDisplayFixedOutput;
  short dmColor;
  short dmDuplex;
  short dmYResolution;
  short dmTTOption;
  short dmCollate;
  WCHAR dmFormName[32];
  WORD dmLogPixels;
  DWORD dmBitsPerPel;
  DWORD dmPelsWidth;
  DWORD dmPelsHeight;
  DWORD dmDisplayFlags;
  DWORD dmDisplayFrequency;
  DWORD dmICMMethod;
  DWORD dmICMIntent;
  DWORD dmMediaType;
  DWORD dmDitherType;
  DWORD dmReserved1;
  DWORD dmReserved2;
  DWORD dmPanningWidth;
  DWORD dmPanningHeight;
} DEVMODEW, *PDEVMODEW, *LPDEVMODEW;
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

typedef void* HPEN;
typedef struct tagBITMAPINFOHEADER {
  DWORD biSize;
  LONG biWidth;
  LONG biHeight;
  WORD biPlanes;
  WORD biBitCount;
  DWORD biCompression;
  DWORD biSizeImage;
  LONG biXPelsPerMeter;
  LONG biYPelsPerMeter;
  DWORD biClrUsed;
  DWORD biClrImportant;
} BITMAPINFOHEADER, *PBITMAPINFOHEADER, *LPBITMAPINFOHEADER;

typedef struct tagRGBQUAD {
  BYTE rgbBlue;
  BYTE rgbGreen;
  BYTE rgbRed;
  BYTE rgbReserved;
} RGBQUAD;

typedef struct tagBITMAPINFO {
  BITMAPINFOHEADER bmiHeader;
  RGBQUAD bmiColors[1];
} BITMAPINFO, *PBITMAPINFO, *LPBITMAPINFO;

typedef struct tagPAINTSTRUCT {
  HDC hdc;
  BOOL fErase;
  RECT rcPaint;
  BOOL fRestore;
  BOOL fIncUpdate;
  BYTE rgbReserved[32];
} PAINTSTRUCT, *PPAINTSTRUCT;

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

typedef struct tagWNDCLASSA {
  UINT style;
  WNDPROC lpfnWndProc;
  int cbClsExtra;
  int cbWndExtra;
  HINSTANCE hInstance;
  HICON hIcon;
  HCURSOR hCursor;
  HBRUSH hbrBackground;
  LPCSTR lpszMenuName;
  LPCSTR lpszClassName;
} WNDCLASSA, *LPWNDCLASSA;
typedef WNDCLASSA WNDCLASS;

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
#define WS_EX_TOOLWINDOW              0x00000080L
#define WS_EX_STATICEDGE              0x00020000L
#define WS_OVERLAPPEDWINDOW           0x00CF0000L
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
#define WM_PAINT                      0x000F
#define WM_CLOSE                      0x0010
#define WM_QUIT                       0x0012
#define WM_SETFONT                    0x0030
#define WM_KEYDOWN                    0x0100
#define WM_COMMAND                    0x0111
#define WM_CTLCOLORSTATIC             0x0138
#define WM_LBUTTONDOWN                0x0201
#define WM_RBUTTONDOWN                0x0204
#define WM_APP                        0x8000
#define CS_VREDRAW                    0x0001
#define CS_HREDRAW                    0x0002
#define TRANSPARENT                   1
#define OPAQUE                        2
#define PS_SOLID                      0
#define WHITE_BRUSH                   0
#define BLACK_BRUSH                   4
#define NULL_BRUSH                    5
#define HOLLOW_BRUSH                  NULL_BRUSH
#define DIB_RGB_COLORS                0
#define BI_RGB                        0
#define BI_RLE8                       1
#define BI_RLE4                       2
#define BI_BITFIELDS                  3
#define SRCCOPY                       0x00CC0020UL
#define DT_LEFT                       0x00000000
#define DT_CENTER                     0x00000001
#define DT_RIGHT                      0x00000002
#define DT_TOP                        0x00000000
#define DT_VCENTER                    0x00000004
#define DT_BOTTOM                     0x00000008
#define DT_WORDBREAK                  0x00000010
#define DT_SINGLELINE                 0x00000020
#define DT_NOCLIP                     0x00000100
#define DT_END_ELLIPSIS               0x00008000
#define SW_SHOW                       5
#define SW_HIDE                       0
#define SW_SHOWNORMAL                 1
#define SW_RESTORE                    9
#define SW_SHOWDEFAULT                10
#define CW_USEDEFAULT                 ((int)0x80000000)
#define SWP_NOSIZE                    0x0001
#define SWP_NOMOVE                    0x0002
#define SWP_NOZORDER                  0x0004
#define SWP_NOACTIVATE                0x0010
#define SWP_FRAMECHANGED              0x0020
#define SWP_NOCOPYBITS                0x0100
#define SWP_DRAWFRAME                 SWP_FRAMECHANGED
#define GWL_STYLE                     (-16)
#define GWL_EXSTYLE                   (-20)
#define GW_OWNER                      4
#define SM_CXSCREEN                   0
#define SM_CYSCREEN                   1
#define COLOR_WINDOW                  5
#define VK_TAB                        0x09
#define VK_RETURN                     0x0D
#define VK_ESCAPE                     0x1B
#define FW_NORMAL                     400
#define FW_THIN                       100
#define FW_EXTRALIGHT                 200
#define FW_LIGHT                      300
#define FW_MEDIUM                     500
#define FW_SEMIBOLD                   600
#define FW_BOLD                       700
#define FW_EXTRABOLD                  800
#define FW_HEAVY                      900
#define ANSI_CHARSET                  0
#define OUT_DEFAULT_PRECIS            0
#define CLIP_DEFAULT_PRECIS           0
#define DEFAULT_QUALITY               0
#define DEFAULT_PITCH                 0
#define FIXED_PITCH                   1
#define VARIABLE_PITCH                2
#define FF_DONTCARE                   0
#define FF_ROMAN                      16
#define FF_SWISS                      32
#define FF_MODERN                     48
#define FF_SCRIPT                     64
#define FF_DECORATIVE                 80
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

extern "C" int WINAPI GetWindowTextLengthA(HWND hWnd);
extern "C" int WINAPI GetWindowTextA(HWND hWnd, LPSTR lpString, int nMaxCount);
extern "C" LRESULT WINAPI SendMessageA(HWND hWnd, UINT Msg, WPARAM wParam,
                                       LPARAM lParam);
extern "C" BOOL WINAPI PostMessageA(HWND hWnd, UINT Msg, WPARAM wParam,
                                    LPARAM lParam);
extern "C" LONG WINAPI GetWindowLongA(HWND hWnd, int index);
extern "C" LONG WINAPI SetWindowLongA(HWND hWnd, int index, LONG value);
extern "C" HWND WINAPI CreateWindowExA(DWORD exstyle, LPCSTR class_name,
                                       LPCSTR window_name, DWORD style,
                                       int x, int y, int width, int height,
                                       HWND parent, HMENU menu, HINSTANCE instance,
                                       LPVOID param);
extern "C" LRESULT WINAPI DefWindowProcA(HWND hWnd, UINT Msg, WPARAM wParam,
                                         LPARAM lParam);
extern "C" ATOM WINAPI RegisterClassA(const WNDCLASSA *wc);
extern "C" BOOL WINAPI GetMessageA(LPMSG msg, HWND hWnd, UINT min, UINT max);
extern "C" LRESULT WINAPI DispatchMessageA(const MSG *msg);
extern "C" HMODULE WINAPI GetModuleHandleA(LPCSTR name);
extern "C" HWND WINAPI GetWindow(HWND hWnd, UINT cmd);
extern "C" DWORD WINAPI GetWindowThreadProcessId(HWND hWnd, DWORD *process_id);
extern "C" BOOL WINAPI EnumDisplaySettingsW(LPCWSTR device_name, DWORD mode_num,
                                             DEVMODEW *dev_mode);
extern "C" BOOL WINAPI AttachConsole(DWORD process_id);
extern "C" BOOL WINAPI FreeConsole(void);
extern "C" BOOL WINAPI GetConsoleScreenBufferInfo(
    HANDLE output, CONSOLE_SCREEN_BUFFER_INFO *info);
extern "C" BOOL WINAPI ReadConsoleOutputCharacterW(
    HANDLE output, LPWSTR text, DWORD length, COORD origin, DWORD *read);
extern "C" BOOL WINAPI WriteConsoleInputW(
    HANDLE input, const INPUT_RECORD *records, DWORD count, DWORD *written);
extern "C" BOOL WINAPI SetConsoleCtrlHandler(BOOL (*handler)(DWORD),
                                              BOOL add);
extern "C" BOOL WINAPI IsIconic(HWND hWnd);
extern "C" BOOL WINAPI IsWindowVisible(HWND hWnd);
extern "C" BOOL WINAPI BringWindowToTop(HWND hWnd);
extern "C" void WINAPI SwitchToThisWindow(HWND hWnd, BOOL alt_tab);
extern "C" BOOL WINAPI AttachThreadInput(DWORD attach, DWORD attach_to,
                                         BOOL attach_flag);

extern "C" HPEN WINAPI CreatePen(int style, int width, COLORREF color);
extern "C" HFONT WINAPI CreateFontA(int height, int width, int escapement,
                                    int orientation, int weight, DWORD italic,
                                    DWORD underline, DWORD strikeout,
                                    DWORD charset, DWORD out_precision,
                                    DWORD clip_precision, DWORD quality,
                                    DWORD pitch_and_family, LPCSTR face);
extern "C" HGDIOBJ WINAPI SelectObject(HDC dc, HGDIOBJ object);
extern "C" HGDIOBJ WINAPI GetStockObject(int index);
extern "C" int WINAPI FillRect(HDC dc, const RECT *rect, HBRUSH brush);
extern "C" int WINAPI FrameRect(HDC dc, const RECT *rect, HBRUSH brush);
extern "C" int WINAPI DrawTextA(HDC dc, LPCSTR text, int length, RECT *rect,
                                UINT format);
extern "C" BOOL WINAPI TextOutA(HDC dc, int x, int y, LPCSTR text, int length);
extern "C" int WINAPI StretchDIBits(HDC dc, int x_dst, int y_dst, int w_dst,
                                    int h_dst, int x_src, int y_src, int w_src,
                                    int h_src, const void *bits,
                                    const BITMAPINFO *info, UINT usage,
                                    DWORD rop);
extern "C" int WINAPI SetBkMode(HDC dc, int mode);
extern "C" HDC WINAPI BeginPaint(HWND hWnd, PAINTSTRUCT *ps);
extern "C" BOOL WINAPI EndPaint(HWND hWnd, const PAINTSTRUCT *ps);
extern "C" BOOL WINAPI InvalidateRect(HWND hWnd, const RECT *rect, BOOL erase);
extern "C" BOOL WINAPI Rectangle(HDC dc, int left, int top, int right,
                                 int bottom);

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
