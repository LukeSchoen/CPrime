// Win32 and COM declarations used by CL's native build tools.
#include <windows.h>
#include <winsock2.h>
#include <objbase.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

int main(void)
{
    char *copy = _strdup("xml");
    wchar_t source[3] = {L'a', L'b', 0};
    wchar_t target[3] = {0, 0, 0};
    wchar_t *copied = wmemcpy(target, source, 3);
    wchar_t module[MAX_PATH];
    char mz[2] = {0, 0};
    DWORD read = 0;
    LARGE_INTEGER zero;
    zero.QuadPart = 0;
    HANDLE self = INVALID_HANDLE_VALUE;
    int executable_head = 0;
    if (GetModuleFileNameW(NULL, module, MAX_PATH)
        && (self = CreateFileW(module, GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                               NULL)) != INVALID_HANDLE_VALUE) {
        executable_head = SetFilePointerEx(self, zero, NULL, FILE_BEGIN)
            && ReadFile(self, mz, 2, &read, NULL)
            && read == 2 && mz[0] == 'M' && mz[1] == 'Z';
        CloseHandle(self);
    }
    int ok = copy != 0 && strcmp(copy, "xml") == 0
        && copied == target && target[0] == L'a' && target[1] == L'b'
        && executable_head
        && INADDR_LOOPBACK == 0x7f000001UL
        && XmlNodeType_EndElement == 15
        && DtdProcessing_Prohibit == 0
        && XmlReaderProperty_DtdProcessing == 4
        && sizeof(IID_IXmlReader) == 16
        && sizeof(IXmlReaderVtbl) == 208
        && MB_ERR_INVALID_CHARS == 0x8;
    printf("%s %ls %d %u %u %u %u %u %u\n", copy ? copy : "", target,
           executable_head,
           (unsigned)XmlNodeType_EndElement,
           (unsigned)DtdProcessing_Prohibit,
           (unsigned)XmlReaderProperty_DtdProcessing,
           (unsigned)sizeof(IID_IXmlReader),
           (unsigned)sizeof(IXmlReaderVtbl),
           (unsigned)MB_ERR_INVALID_CHARS);
    free(copy);
    return ok ? 0 : 1;
}
