/* The vendored Windows SDK shipped no <psapi.h>, so CommonLib's
   clProcessList.cpp - which includes <windows.h>, <tchar.h> and <psapi.h>
   and calls EnumProcesses, EnumProcessModules and GetModuleBaseName -
   reported `include file 'psapi.h' not found`.  On Windows 7 and later the
   classic PSAPI entry points are the K32* exports of kernel32, which the
   packaged kernel32.def carries, so the header maps each classic spelling
   onto its K32* name.  The case exercises the consumer's three calls and
   pins the two structures the surrounding process code uses. */
// EXPECT_EXIT: 0
#include <windows.h>
#include <tchar.h>
#include <psapi.h>

int main()
{
  if (sizeof(MODULEINFO) != 24) return 1;
  if (sizeof(PROCESS_MEMORY_COUNTERS) != 72) return 2;

  DWORD pids[64];
  DWORD needed = 0;
  if (!EnumProcesses(pids, sizeof(pids), &needed)) return 3;
  DWORD count = needed / sizeof(DWORD);
  if (count == 0) return 4;
  if (count > sizeof(pids) / sizeof(pids[0])) return 5;

  HANDLE self = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE,
                            GetCurrentProcessId());
  if (self == NULL) return 6;

  HMODULE modules[16];
  DWORD moduleBytes = 0;
  if (!EnumProcessModules(self, modules, sizeof(modules), &moduleBytes)) return 7;
  if (moduleBytes < sizeof(HMODULE)) return 8;

  TCHAR base[MAX_PATH];
  base[0] = 0;
  DWORD written = GetModuleBaseName(self, modules[0], base, MAX_PATH);
  if (written == 0) return 9;
  if (base[0] == 0) return 10;

  CloseHandle(self);
  return 0;
}
