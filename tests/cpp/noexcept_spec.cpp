// The `noexcept` *specifier* - on a function and on a destructor.  It changes a
// program that throws out of such a function (terminate) and nothing in one that
// does not, so what this case proves is that the specifier is *accepted* and that
// it does not disturb a program that never throws.  The `noexcept(expr)`
// *operator* is out of set: tests/negative/cxx17_gap/noexcept_operator.cpp.
#include <cstdio>

struct Guard {
  ~Guard() noexcept { printf("guard\n"); }
};

int safe(int x) noexcept { return x + 1; }

int main() {
  Guard g;
  printf("%d\n", safe(41));
  return safe(41) - 42;
}
