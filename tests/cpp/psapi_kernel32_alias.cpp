#include <windows.h>
#include <tchar.h>
#include <psapi.h>

int main() {
  DWORD processes[16] = {};
  DWORD needed = 0;
  if (!EnumProcesses(processes, sizeof(processes), &needed) || needed == 0)
    return 1;
  HMODULE modules[8] = {};
  DWORD module_bytes = 0;
  if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules),
                          &module_bytes)
      || module_bytes < sizeof(HMODULE))
    return 2;
  TCHAR name[MAX_PATH] = {};
  return GetModuleBaseName(GetCurrentProcess(), modules[0], name, MAX_PATH)
             ? 0
             : 3;
}
