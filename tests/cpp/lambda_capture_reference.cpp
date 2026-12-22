// A lambda that captures a name *by value* copies the value, and when that name
// is itself a reference the value copied is the *referent's*.  Capturing the
// reference instead left the closure holding the source's slot address, so a
// read of a member went through a pointer to a pointer.
#include <cstdio>

struct S { int v; };

int main() {
  S s;
  s.v = 7;
  const S& r = s;                       // a reference to the object
  auto w = [=]() -> int { return r.v; };  // by value: a copy of `s`
  int a = w();
  s.v = 9;                              // the copy was taken already ...
  int b = w();
  std::printf("%d %d %d\n", a, b, s.v);

  // The same through a handler-like shape: a reference parameter captured by
  // value, which is what a `std::function` payload does.
  auto byref = [&r]() -> int { return r.v; };   // by reference: aliases `s`
  std::printf("%d\n", byref());
  return 0;
}
