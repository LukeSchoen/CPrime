// References and by-value class passing: member access through a reference, a
// reference returned from a function, and a record that comes back through the
// hidden return buffer because it is larger than a register.
extern "C" int printf(const char*, ...);

struct Span {
  int lo, hi;
  Span() { lo = 0; hi = 0; }
  Span(int a, int b) { lo = a; hi = b; }
  int total() const { return lo + hi; }
  int& first() { return lo; }
};

Span make(int a, int b) { Span s(a, b); return s; }
int combine(const Span& x, const Span& y) { return x.total() + y.total(); }
void bump(Span s) { s.lo = 999; }          // by value: the caller must not see it
int take_rv(int&& v) { return v; }         // an xvalue binds an `int&&` parameter

int main() {
  Span a(3, 4);
  Span b = make(10, 20);
  bump(a);
  a.first() = 5;
  printf("%d %d %d %d\n", a.lo, a.hi, b.lo, b.hi);
  printf("%d\n", combine(a, b));
  // A cast to a reference type names the *object*, not its value: the reference
  // holds the address, so writing through it changes `n` and reading through it
  // reads `n`.  (`static_cast<int&&>(n)` used to hold the value 21 as an
  // address, which faulted the moment it was read.)
  int n = 21;
  int&& rv = static_cast<int&&>(n);
  rv = 22;
  printf("%d %d\n", n, take_rv(static_cast<int&&>(n)));
  printf("%d\n", (int&&)n);
  return a.total();
}
