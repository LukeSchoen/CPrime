// Members declared in the class and defined out of line - the shape a program
// written header-first uses everywhere: `Ret Class::name(args) { ... }`,
// `Class::Class(args) : member(v) { ... }`, and a virtual override defined
// outside its class.
//
// The definition's parameter list is the one the body reads (its names and
// const-ness), while the symbol is the one the class declared, so call sites and
// the vtable keep pointing at it.
#include <cstdio>

struct Counter {
  int n;
  Counter();
  Counter(int start);
  int get() const;
  void bump();
  double scaled(double f) const;
};

Counter::Counter() { n = 0; }
Counter::Counter(int start) : n(start) {}
int Counter::get() const { return n; }
void Counter::bump() { n = n + 1; }
double Counter::scaled(double f) const { return n * f; }

struct Base {
  virtual int kind() const;
  virtual ~Base() {}
};

struct Derived : Base {
  int kind() const;
};

int Base::kind() const { return 1; }
int Derived::kind() const { return 2; }

struct Plain {
  int a;
  int b;
};

int main() {
  Counter a;
  Counter b(10);
  a.bump();
  b.bump();
  printf("%d %d %.1f\n", a.get(), b.get(), b.scaled(2.5));

  Base base;
  Derived der;
  Base* p = &der;
  printf("%d %d %d\n", base.kind(), der.kind(), p->kind());

  // A value-initialized temporary of a class with no declared constructor.
  printf("%d %d\n", Plain().a, Plain().b);
  return a.get();
}
