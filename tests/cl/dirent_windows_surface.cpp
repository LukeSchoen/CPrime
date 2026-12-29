// Mimic CL's lean Win32 surface: it defines `_WINDOWS_` and supplies only the
// wide directory record plus the wide find calls (and its FindFirstFileA
// declaration uses WIN32_FIND_DATAW).  cprime's shipped dirent.h still needs the
// ANSI record and A-suffixed calls, and must resolve them to the real Win32
// ABI rather than an implicit int member type.
#define _WINDOWS_ 1
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(long long)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
typedef void *HANDLE;
typedef int BOOL;
typedef unsigned long DWORD;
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

extern "C" HANDLE FindFirstFileA(const char *, WIN32_FIND_DATAW *);
extern "C" HANDLE FindFirstFileW(const wchar_t *, WIN32_FIND_DATAW *);
extern "C" BOOL FindNextFileW(HANDLE, WIN32_FIND_DATAW *);
extern "C" BOOL FindClose(HANDLE);

#include <dirent.h>

int main()
{
  DIR *ansi = opendir(".");
  if (!ansi) return 1;
  int count = 0;
  while (readdir(ansi)) count++;
  closedir(ansi);
  if (!count) return 2;

  _WDIR *wide = _wopendir(L".");
  if (!wide) return 3;
  _wreaddir(wide);
  _wclosedir(wide);
  return 0;
}
