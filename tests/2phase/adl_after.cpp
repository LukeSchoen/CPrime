// The partner of adl_before.cpp: the helper is declared and defined *after* the
// template.  A definition-point lookup would not find it; argument-dependent
// lookup at the instantiation does, so the answer is unchanged (42).  Together
// the two files show that a dependent name is found at instantiation while
// early_bound.cpp shows a non-dependent one is not.
extern "C" int printf(const char*, ...);

namespace tools {
  struct box { int v; };
  int unpack(box);
}

template <class T>
int total(T t) { return unpack(t); }

namespace tools {
  int unpack(box b) { return b.v; }
}

int main() {
  tools::box b;
  b.v = 42;
  printf("%d\n", total(b));
  return 0;
}
