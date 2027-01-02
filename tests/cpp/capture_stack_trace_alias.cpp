#include <windows.h>

int main() {
  void* frames[2] = {};
  USHORT count = CaptureStackBackTrace(0, 2, frames, 0);
  return count != 0 && frames[0] != 0 ? 0 : 1;
}
