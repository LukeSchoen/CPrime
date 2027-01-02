#ifndef CPRIME_PSAPI_H
#define CPRIME_PSAPI_H

#include <windows.h>

typedef struct _MODULEINFO {
  LPVOID lpBaseOfDll;
  DWORD SizeOfImage;
  LPVOID EntryPoint;
} MODULEINFO;

typedef struct _PROCESS_MEMORY_COUNTERS {
  DWORD cb;
  DWORD PageFaultCount;
  SIZE_T PeakWorkingSetSize;
  SIZE_T WorkingSetSize;
  SIZE_T QuotaPeakPagedPoolUsage;
  SIZE_T QuotaPagedPoolUsage;
  SIZE_T QuotaPeakNonPagedPoolUsage;
  SIZE_T QuotaNonPagedPoolUsage;
  SIZE_T PagefileUsage;
  SIZE_T PeakPagefileUsage;
} PROCESS_MEMORY_COUNTERS;

extern "C" BOOL K32EnumProcesses(DWORD*, DWORD, DWORD*);
extern "C" BOOL K32EnumProcessModules(HANDLE, HMODULE*, DWORD, DWORD*);
extern "C" DWORD K32GetModuleBaseNameA(HANDLE, HMODULE, char*, DWORD);
extern "C" DWORD K32GetModuleBaseNameW(HANDLE, HMODULE, wchar_t*, DWORD);

/* The classic PSAPI names are K32 exports of kernel32 on Windows 7+. */
#define EnumProcesses K32EnumProcesses
#define EnumProcessModules K32EnumProcessModules
#define GetModuleBaseNameA K32GetModuleBaseNameA
#define GetModuleBaseNameW K32GetModuleBaseNameW

#endif
