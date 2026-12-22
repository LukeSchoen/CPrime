// Member templates: a `template` inside a class is captured and replayed per
// argument list, and the instance becomes a member, so `this` and the class's
// other members are in scope.
extern "C" int printf(const char*, ...);

struct S {
  int base;
  S() { base = 100; }
  template <class T>
  T id(T v) { return v; }
  template <class T>
  T add(T v) { return v + base; }
};

template <class T>
struct Wrap {
  T v;
  Wrap(T x) { v = x; }
  template <class U>
  T scale(U k) { return v * (T)k; }
};

int main() {
  S s;
  Wrap<int> w(6);
  printf("%d %d %f\n", s.id(3), s.add(5), s.id(2.5));
  printf("%d %f\n", w.scale(3), s.id(1.5));
  return s.add(5) - 100;
}
