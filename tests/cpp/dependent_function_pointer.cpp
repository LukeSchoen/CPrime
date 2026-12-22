// A data member whose *type* is a template parameter that a call is made on:
// `F f; ... f();` with `F` bound to a function pointer.  The member's type is
// only known when the enclosing class template is instantiated, so the call
// resolves against the substitution.
#include <cstdio>

int one() { return 1; }
int two() { return 2; }

template <class F>
struct Slot {
  F f;
  int call() const { return f(); }
};

int main() {
  Slot<int (*)()> s;
  s.f = &one;
  int a = s.call();
  s.f = &two;
  int b = s.call();
  std::printf("%d %d\n", a, b);
  return 0;
}
