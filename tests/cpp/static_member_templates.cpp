// A *static member function template* called with deduced arguments, and the
// address of a static member of a *class-template instance*.  Both reach a
// member the class's own body declared, so both go through the instance the
// template makes rather than the template's own (never emitted) symbol - the
// shape a `std::function` holder's thunks are written with.
#include <cstdio>

int one() { return 1; }
int plus_one(int n) { return n + 1; }

struct Ops {
  template <class F> static int apply(F f) { return f(); }
  template <class R, class A> static R apply1(R (*f)(A), A a) { return f(a); }
  static int plain(int (*f)()) { return f(); }
};

template <class T>
struct Th {
  static int get() { return 5; }
};

int main() {
  int a = Ops::apply(&one);            // deduced, no argument
  int b = Ops::apply1(&plus_one, 4);   // deduced from two parameters
  int (*fp)() = &Th<int>::get;         // a class-template instance's static
  std::printf("%d %d %d\n", a, b, fp());
  std::printf("%d\n", Ops::plain(&one));
  return 0;
}
