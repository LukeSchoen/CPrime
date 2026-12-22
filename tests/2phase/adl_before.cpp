// Two-phase lookup, half two: the call `unpack(t)` depends on the template
// parameter, so it is resolved at instantiation and its candidate set includes
// the associated namespace of the argument.  Here the helper is defined before
// the template; adl_after.cpp defines it after.  The answer must be the same,
// because a dependent call is not bound at the definition point at all.
extern "C" int printf(const char*, ...);

namespace tools {
  struct box { int v; };
  int unpack(box b) { return b.v; }
}

template <class T>
int total(T t) { return unpack(t); }

int main() {
  tools::box b;
  b.v = 42;
  printf("%d\n", total(b));
  return 0;
}
