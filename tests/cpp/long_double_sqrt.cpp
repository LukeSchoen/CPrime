// On Windows x64, long double is double.  sqrtl therefore has the same ABI as
// the scalar CRT sqrt entry point even though the DLL does not export sqrtl.
#include <cmath>

extern "C" int printf(const char*, ...);

int main() {
  long double root = sqrtl(81.0L);
  printf("%.1f\n", (double)root);
  return root == 9.0L ? 0 : 1;
}
