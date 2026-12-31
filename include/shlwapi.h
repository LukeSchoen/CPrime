#ifndef CPRIME_SHLWAPI_H
#define CPRIME_SHLWAPI_H

#include <windows.h>
#include <objidl.h>

typedef int FILETYPEATTRIBUTEFLAGS;

#define FTA_Show       0x00000001
#define FTA_NoEdit     0x00000002
#define FTA_NoRemove   0x00000004

extern "C" BOOL WINAPI PathIsRelativeW(LPCWSTR path);
extern "C" HRESULT WINAPI SHCreateStreamOnFileEx(
    LPCWSTR path, DWORD mode, DWORD attributes, BOOL create,
    IStream *template_stream, IStream **stream);

#endif
