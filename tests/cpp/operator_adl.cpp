// An operator is a function call, so its candidate set includes the operators
// the *operand classes* declare beside themselves ([over.match.oper]/3): the
// argument-dependent half.  `lib::Vec v; v + 1` finds `lib::operator+(Vec, int)`
// even though ordinary lookup at the call site never enters `namespace lib`, and
// `1 + v` finds it from the *right* operand - the shape a shipped header needs
// for `'x' + text`.  A member operator is still the class's own first choice,
// and a class with none keeps its conversion-operator fallback.
extern "C" int printf(const char*, ...);

namespace lib {

struct Vec { int x; };

Vec operator+(Vec a, int b) { Vec r; r.x = a.x + b; return r; }
Vec operator+(int a, Vec b) { Vec r; r.x = a + b.x; return r; }
Vec operator+(Vec a, Vec b) { Vec r; r.x = a.x + b.x; return r; }
bool operator==(Vec a, Vec b) { return a.x == b.x; }
bool operator!=(Vec a, Vec b) { return a.x != b.x; }
bool operator<(Vec a, Vec b) { return a.x < b.x; }

// A plain function too: the same finding rule, and the same reason the
// namespace a class was declared in has to be recoverable *after* the block has
// closed (`namespace other` below opens after this one and used to displace it).
int twice(Vec a) { return a.x * 2; }

}  // namespace lib

namespace other {

// A class with a *member* operator: the member set is what the language looks
// at first, and this one must win over anything declared elsewhere.
struct Counter {
  int n;
  Counter operator+(int b) const { Counter r; r.n = n + b; return r; }
};

// A class with no operator at all, only a conversion: `n + 1` still adds.
struct Number {
  int n;
  operator int() const { return n; }
};

}  // namespace other

int main() {
  lib::Vec a; a.x = 2;
  lib::Vec b; b.x = 5;
  lib::Vec from_right = a + 3;          // ADL on the left operand
  lib::Vec from_left = 3 + a;           // ADL on the right operand
  lib::Vec sum = a + b;
  int cmp = (a == a) && (a != b) && (a < b);
  int doubled = twice(a);               // unqualified call, found by ADL
  other::Counter c; c.n = 4;
  other::Counter d = c + 1;             // the member operator
  other::Number num; num.n = 6;
  int arithmetic = num + 1;             // the conversion fallback
  printf("%d %d %d %d %d %d %d\n", from_right.x, from_left.x, sum.x, cmp,
         doubled, d.n, arithmetic);
  return 0;
}
