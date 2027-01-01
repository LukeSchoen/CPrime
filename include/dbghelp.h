#ifndef CPRIME_DBGHELP_H
#define CPRIME_DBGHELP_H

#include <windows.h>

typedef struct _SYMBOL_INFO {
  ULONG SizeOfStruct;
  ULONG TypeIndex;
  ULONG64 Reserved[2];
  ULONG Index;
  ULONG Size;
  ULONG64 ModBase;
  ULONG Flags;
  ULONG64 Value;
  ULONG64 Address;
  ULONG Register;
  ULONG Scope;
  ULONG Tag;
  ULONG NameLen;
  ULONG MaxNameLen;
  CHAR Name[1];
} SYMBOL_INFO, *PSYMBOL_INFO;

extern "C" BOOL SymInitialize(HANDLE hProcess, LPCSTR UserSearchPath,
                              BOOL fInvadeProcess);
extern "C" BOOL SymFromAddr(HANDLE hProcess, DWORD64 Address,
                            DWORD64 *Displacement, PSYMBOL_INFO Symbol);
extern "C" BOOL SymCleanup(HANDLE hProcess);

#endif
