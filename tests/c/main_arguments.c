// main(int, char**) receives the real narrow command line, including quoted
// arguments.  The outer invocation is one element, so it launches a guarded
// child with two arguments and forwards the child's result.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    const char *marker = "CPRIME_MAIN_ARGS_CHILD";
    if (argc == 1) {
        wchar_t exe[MAX_PATH];
        wchar_t command[MAX_PATH + 64];
        STARTUPINFOW startup = {sizeof(startup)};
        PROCESS_INFORMATION process;
        DWORD code = 0;
        if (getenv(marker)) return 2;
        if (!SetEnvironmentVariableA(marker, "1")) return 3;
        if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return 4;
        swprintf_s(command, MAX_PATH + 64, L"\"%ls\" alpha \"two words\"", exe);
        if (!CreateProcessW(exe, command, NULL, NULL, TRUE, 0, NULL, NULL,
                            &startup, &process))
            return 5;
        CloseHandle(process.hThread);
        if (WaitForSingleObject(process.hProcess, 30000) != WAIT_OBJECT_0
            || !GetExitCodeProcess(process.hProcess, &code)) {
            TerminateProcess(process.hProcess, 1);
            CloseHandle(process.hProcess);
            return 6;
        }
        CloseHandle(process.hProcess);
        return code == 0 ? 0 : 7;
    }

    printf("%d %s %s\n", argc, argc > 1 ? argv[1] : "",
           argc > 2 ? argv[2] : "");
    return argc == 3 && strcmp(argv[1], "alpha") == 0
        && strcmp(argv[2], "two words") == 0 ? 0 : 1;
}
