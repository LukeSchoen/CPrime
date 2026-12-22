// Default arguments and conversion operators - two things ordinary C++ writes
// without thinking.
//
// A default argument's *tokens* are kept at the declaration and replayed by a
// call that omits it, so `add(1)` passes `add(1, 10)`, and a constructor with a
// default (`S(int x = 5)`) runs for `S a;`.
//
// A conversion operator (`operator bool`, `operator int`) applies wherever a
// class value is used as a scalar: a condition, an initializer, an argument, and
// a built-in operator (`n + 1` converts n first).
#include <cstdio>

int add(int a, int b = 10) { return a + b; }
int three(int a, int b = 2, int c = 3) { return a * 100 + b * 10 + c; }

struct S {
  int v;
  S(int x = 5) { v = x; }
  int get() const { return v; }
};

struct Flag {
  int v;
  Flag(int x) : v(x) {}
  operator bool() const { return v != 0; }
};

struct Num {
  int v;
  Num(int x) : v(x) {}
  operator int() const { return v * 2; }
};

struct Ptr {
  int* p;
  Ptr(int* q) : p(q) {}
  operator int*() const { return p; }
};

int take_int(int v) { return v + 1; }

int main() {
  // Default arguments, on a free function and on a constructor.
  printf("%d %d %d %d\n", add(1), add(1, 2), three(4), three(4, 5, 6));
  S a;
  S b(9);
  printf("%d %d\n", a.get(), b.get());

  // `operator bool` in conditions and as an argument.
  Flag f(0), g(5);
  printf("%d %d\n", f ? 1 : 0, g ? 1 : 0);
  if (g) printf("g-yes\n");
  while (f) { printf("never\n"); break; }

  // `operator int` in an initializer, a built-in operator and an argument.
  Num n(7);
  int x = n;
  int y = n + 1;
  printf("%d %d %d\n", x, y, take_int(n));

  // `operator int*` yielding a pointer.
  int target = 42;
  Ptr p(&target);
  int* q = p;
  printf("%d\n", *q);

  // A conversion in a return position.
  printf("%d\n", (int)n);
  return 0;
}
