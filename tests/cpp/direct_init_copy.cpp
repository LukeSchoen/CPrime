// Direct initialization `T x(y)`: a single argument that is a `T` - an object,
// or an rvalue that yields one - initializes `x` with the class's copy or move
// constructor, the implicit one when the class declares neither.  `T x = y;`
// and `T x(y)` with a user copy constructor follow the same path, including a
// class that has only a default constructor.
//
// The same rule is what makes `T x(y)` a declaration of an *object* when `y` is
// a value rather than a type, even for a class with no constructor at all.
#include <cstdio>

// (1) a class template with a user default constructor and an implicit copy
template <class T> struct S {
  T v;
  S() { v = 0; }
};

// (2) the same shape without a template
struct N { int a; N() { a = 5; } };

// (3) the implicit copy still wins over `D(int)` when the argument is a `D`
struct D { int a; D(int x = 3) { a = x; } };

// (4) an aggregate with no constructor of its own
struct P { int a; };

// (5) a user copy constructor is still the one that runs (the control)
struct C { int a; C() { a = 1; } C(const C& o) { a = o.a + 10; } };

// (6) copy-initialization from a *value of another type*: the converting
// constructor of `Text` takes the literal ([dcl.init]/17.6.3), which is a
// constructor call and not an assignment into storage nobody initialized.
struct Text {
  int first;
  Text(const char* s) { first = s[0]; }
};

// (7) a class with a converting constructor from an arithmetic value, and a
// *namespace-scope* object of it: the construction runs from `__cprime_init`
// before `main` (the constant path cannot build it).
struct Num {
  int doubled;
  Num(int v) { doubled = v * 2; }
};

// (8) no constructor of its own: `Aggregate(a)` in an *expression* is the
// implicit copy `Aggregate x = a;` performs - the functional-cast spelling of
// it, which a return or an argument list writes.
struct Aggregate { int a; int b; };

static Num global_num = 21;

S<int> make_s() { S<int> s; s.v = 9; return s; }

int main() {
  S<int> a; a.v = 7;
  S<int> b(a);                       // the implicit copy constructor
  S<int> c(make_s());                // an rvalue of the same type
  printf("S %d %d\n", b.v, c.v);

  N n; N m(n);
  printf("N %d\n", m.a);

  D d(4); D e(d);
  printf("D %d %d\n", d.a, e.a);

  P p; p.a = 6; P q(p);
  printf("P %d\n", q.a);

  C k; C l(k);
  printf("C %d\n", l.a);

  Text t = "ok";
  printf("Text %d\n", t.first);

  Num n2 = 5;
  printf("Num %d %d\n", n2.doubled, global_num.doubled);

  Aggregate src; src.a = 8; src.b = 9;
  Aggregate copy = Aggregate(src);
  const Aggregate& bound = Aggregate(src);
  printf("Aggregate %d %d %d\n", copy.a, copy.b, bound.b);
  return 0;
}
