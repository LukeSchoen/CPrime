#ifndef CPRIME_WINDOWSX_H
#define CPRIME_WINDOWSX_H

#include <windows.h>

#ifndef GET_X_LPARAM
#define GET_X_LPARAM(value) ((int)(short)LOWORD(value))
#endif
#ifndef GET_Y_LPARAM
#define GET_Y_LPARAM(value) ((int)(short)HIWORD(value))
#endif
#ifndef RGB
#define RGB(red, green, blue) \
  ((COLORREF)((BYTE)(red) | ((WORD)((BYTE)(green)) << 8) | \
              ((DWORD)((BYTE)(blue)) << 16)))
#endif
#ifndef GetRValue
#define GetRValue(rgb) ((BYTE)(rgb))
#define GetGValue(rgb) ((BYTE)(((WORD)(rgb)) >> 8))
#define GetBValue(rgb) ((BYTE)((rgb) >> 16))
#endif

#endif
