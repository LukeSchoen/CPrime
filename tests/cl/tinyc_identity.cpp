#include <_mingw.h>

#if !defined(__TINYC__) || __TINYC__ != 928
#error cprime must expose the CPrime TCC-family identity
#endif

int main() {
  return __TINYC__ == 928 ? 0 : 1;
}
