// The pure specifier and the vtable slot it fills.  Before this, `virtual int
// f() = 0;` did not parse, and a virtual call through a base pointer asked the
// linker for a symbol no definition could supply (`cannot link: A$f`).  A pure
// virtual's slot now points at a per-object trap stub (`ud2` then `ret`), so the
// table is complete and only a call to a pure virtual that was never overridden
// faults - which is the standard's own answer.  The golden is recorded from cpc.
#include <cstdio>

struct Shape {
  virtual int f() = 0;
  virtual int never_called() = 0;
  virtual ~Shape() {}
};
struct Circle : Shape {
  int r;
  explicit Circle(int radius) : r(radius) {}
  virtual int f() { return r * 2; }
  virtual int never_called() { return 99; }
};
struct Abstract : Shape {
  virtual int f() { return 7; }
  virtual int never_called() = 0;   // still pure: Abstract stays abstract
};
struct Half : Abstract {
  virtual int never_called() { return 1; }
};

int main() {
  Circle c(21);
  Shape *p = &c;
  int ok = 0;
  ok += (p->f() == 42);
  Half h;
  Shape *q = &h;
  ok += (q->f() == 7 && q->never_called() == 1);
  { Circle local(4); Shape *r = &local; ok += (r->f() == 8); }
  std::printf("%d\n", ok);
  return ok == 3 ? 0 : 1;
}
