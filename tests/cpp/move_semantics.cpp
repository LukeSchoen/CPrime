// Rvalue references and move construction - what makes modern C++ copy less.
//
// An rvalue reference is a distinct type (`T&&`), so a class can say what
// happens when the source is about to die; `static_cast<T&&>(x)` is the cast
// that spells it (which is all `std::move` is), and overload resolution prefers
// a `T&&` parameter over a `const T&` one for an rvalue argument.
#include <cstdio>

int live = 0;

struct Buf {
  int* p;
  int n;

  Buf(int value) : p(new int(value)), n(value) {
    live++;
    printf("make %d\n", n);
  }
  Buf(const Buf& o) : p(new int(*o.p)), n(o.n) {
    live++;
    printf("copy %d\n", n);
  }
  Buf(Buf&& o) : p(o.p), n(o.n) {
    o.p = 0;                       // the source no longer owns anything
    live++;
    printf("move %d\n", n);
  }
  ~Buf() {
    live--;
    printf("kill %d\n", n);
  }
};

// The `std::move` shape: a template that turns its argument into an rvalue.
template <class T>
T&& as_rvalue(T& t) {
  return static_cast<T&&>(t);
}

Buf make_buf(int v) { return Buf(v); }

// A *defaulted* assignment: `= default` has no body of its own, so the language
// infers the memberwise one ([class.copy.assign]/12) - each base and each member
// is assigned, the members' own assignments are *called*, an array is walked
// element by element, and an rvalue source picks the move assignment.
int copies = 0, moves = 0;

struct Counted {
  int v;
  Counted(int x = 0) : v(x) {}
  Counted& operator=(const Counted& o) { copies++; v = o.v; return *this; }
  Counted& operator=(Counted&& o) { moves++; v = o.v; o.v = 0; return *this; }
};

struct Holder {
  Counted one;
  Counted pair[2];
  Holder& operator=(const Holder&) = default;
  Holder& operator=(Holder&&) = default;
};

// A *defaulted constructor* is the same rule for construction: each base and each
// member is copy- or move-constructed from the source ([class.copy.ctor]/10),
// and the members' own constructors are the ones that run.
int ctors = 0;

struct Builds {
  int v;
  Builds(int x = 0) : v(x) {}
  Builds(const Builds& o) : v(o.v) { ctors++; }
  Builds(Builds&& o) : v(o.v) { ctors++; o.v = 0; }
};

struct Defaulted {
  Builds one;
  Builds pair[2];
  Defaulted() {}
  Defaulted(const Defaulted&) = default;
  Defaulted(Defaulted&&) = default;
};

int main() {
  Buf a(1);

  // `T x(mv(a))`: the constructor overload set picks `Buf(Buf&&)`.
  Buf b(as_rvalue(a));
  printf("a=%d b=%d live=%d\n", a.n, b.n, live);

  // `T x = static_cast<T&&>(y)` picks the move constructor too.
  Buf c(3);
  Buf d = static_cast<Buf&&>(c);
  printf("c=%d d=%d live=%d\n", c.n, d.n, live);

  // An lvalue argument copies (`Buf(const Buf&)`), the C++ rule.
  Buf e = b;
  printf("b=%d e=%d live=%d\n", b.n, e.n, live);

  // A returned temporary is elided, not copied.
  Buf f = make_buf(7);
  printf("f=%d live=%d\n", f.n, live);

  Holder h1, h2;
  h2.one.v = 5; h2.pair[0].v = 6; h2.pair[1].v = 7;
  h1 = h2;
  printf("copy %d %d %d copies=%d moves=%d\n", h1.one.v, h1.pair[0].v, h1.pair[1].v, copies, moves);
  Holder h3;
  h3 = static_cast<Holder&&>(h1);
  printf("move %d %d %d copied=%d moved=%d\n", h3.one.v, h3.pair[0].v, h3.pair[1].v, copies, moves);

  Defaulted d1;
  d1.one.v = 11; d1.pair[0].v = 12; d1.pair[1].v = 13;
  Defaulted d2(d1);
  printf("ctor copy %d %d %d ctors=%d\n", d2.one.v, d2.pair[0].v, d2.pair[1].v, ctors);
  Defaulted d3(static_cast<Defaulted&&>(d2));
  printf("ctor move %d %d %d from %d ctors=%d\n", d3.one.v, d3.pair[0].v, d3.pair[1].v, d2.one.v, ctors);
  return 0;
}
