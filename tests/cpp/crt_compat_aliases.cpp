// The CL headers use the public x64 localtime_s spelling, while the Windows
// DLL CRT exports the equivalent ABI as _localtime64_s.
#include <time.h>

extern "C" int printf(const char*, ...);

int main() {
  time_t epoch = 0;
  struct tm brokenDown = {};
  int timeOk = localtime_s(&brokenDown, &epoch) == 0;
  printf("%d\n", timeOk);
  return 0;
}
