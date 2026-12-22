// cv-qualification in the overload table: a const object picks the const
// overload, a mutable one picks the mutable overload, and a const object
// cannot call a member that is not const.
extern "C" int printf(const char*, ...);

struct Counter {
  int v;
  Counter() { v = 0; }
  int kind() const { return 1; }
  int kind() { return 2; }
  int add(int k) { v = v + k; return v; }
  int value() const { return v; }
};

int probe(const Counter& c) { return c.kind(); }
int valueOf(const Counter& c) { return c.value(); }

int main() {
  Counter a;
  const Counter b;
  const Counter& r = a;
  printf("%d %d %d %d\n", a.kind(), b.kind(), r.kind(), probe(b));
  a.add(5);
  printf("%d %d %d\n", a.value(), b.value(), valueOf(a));
  return a.value();
}
