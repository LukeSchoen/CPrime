// Two member-call conversion cases, fenced:
//
//   (a) a member call whose argument needs a *user-defined conversion* used to
//       reach the callee with a garbage `this`, because the hidden-return
//       pointer and `this` were placed in their argument registers before the
//       argument conversions ran - and a conversion is a call that clobbers
//       them (`build/w3.cpp` added 0 where 2020 was written);
//   (b) a reference parameter reached from an *operator* keeps the operand's
//       address, so the callee writes the caller's variable and not a copy of
//       its value (`operator<<(int& v)`, probe `build/oo_a.cpp`).
#include <cstdio>

struct Year {
  unsigned short value;
  Year(unsigned short v) : value(v) {}
  operator unsigned short() const { return value; }
};

struct Counter {
  int total;
  Counter() : total(0) {}
  void add(unsigned short v) { total += (int)v; }
  void add_years(Year y, unsigned short extra) {
    unsigned short a = y;
    unsigned short b = extra;
    total += (int)a + (int)b;
  }
};

struct Doubler {
  int seen;
  Doubler() : seen(0) {}
  Doubler& operator<<(int& v) {
    v = v * 2;
    seen = v;
    return *this;
  }
};

int main() {
  Counter c;
  Year y(2020);
  c.add(y);                       // (a) the conversion's result must arrive
  std::printf("%d\n", c.total);
  c.add_years(y, (unsigned short)7);   // (a) with a second argument beside it
  std::printf("%d\n", c.total);

  int n = 21;
  Doubler d;
  d << n;                         // (b) the callee writes `n` itself
  std::printf("%d %d\n", n, d.seen);
  return 0;
}
