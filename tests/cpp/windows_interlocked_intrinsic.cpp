#include <windows.h>

extern "C" long _InterlockedExchangeAdd(volatile long *target, long value);

int main() {
  volatile long value = 12;
  long old = _InterlockedExchangeAdd(&value, 5);
  return old == 12 && value == 17 ? 0 : 1;
}
