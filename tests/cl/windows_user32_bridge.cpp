#define UNICODE
#define _UNICODE

#include <tchar.h>
#include <windows.h>

static LRESULT CALLBACK DialogProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  (void)hWnd;
  (void)message;
  (void)wParam;
  (void)lParam;
  return 0;
}

int main()
{
  WNDCLASSEXW windowClass = {};
  windowClass.cbSize = sizeof(WNDCLASSEXW);
  windowClass.lpfnWndProc = DialogProc;
  windowClass.lpszClassName = _T("BridgeProbe");

  LOGFONTW font = {};
  lstrcpy(font.lfFaceName, _T("Arial"));

  RECT rect = { 0, 0, 100, 100 };

  MSG message = {};
  message.message = WM_APP;
  return windowClass.cbSize == sizeof(WNDCLASSEX)
         && sizeof(&AdjustWindowRect) == sizeof(void *)
         && rect.right == 100
         && message.message == WM_APP ? 0 : 1;
}
