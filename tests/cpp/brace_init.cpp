// Braced initialization: a constructor takes a braced list as its argument list,
// an aggregate is initialized member by member, `{}` value-initializes, brace
// elision hands an array member its elements directly, and a braced temporary is
// an object like any other.
#include <array>
#include <cstdio>

struct P {
  int a, b;
};

struct Q {
  int a;
  Q(int x) { a = x * 2; }   // the constructor runs: `Q{5}` gives 10, not 5
};

struct R {
  P p;
  int c;
};

struct A {
  int v[3];
};

P make(int x) { return P{x, x + 1}; }

int main() {
  P p{7, 8};
  P q{};
  P r = {1, 2};
  printf("%d %d %d %d %d %d\n", p.a, p.b, q.a, q.b, r.a, r.b);

  // A constructor's braces are its arguments.
  Q ctor{5};
  Q paren(6);
  printf("%d %d\n", ctor.a, paren.a);

  // Brace elision: the array member takes the elements without inner braces, and
  // an `std::array` is just a class with an array member.
  A agg{1, 2, 3};
  std::array<int, 3> stdarr = {4, 5, 6};
  printf("%d %d %d %d %d %d\n", agg.v[0], agg.v[1], agg.v[2],
         stdarr[0], stdarr[1], stdarr[2]);

  // Nested aggregates, an explicit-temporary return, and a braced temporary.
  R nested = {{9, 10}, 11};
  P made = make(12);
  printf("%d %d %d %d %d\n", nested.p.a, nested.p.b, nested.c, made.a, made.b);

  int v[] = {1, 2, 3, 4};
  printf("%d %d\n", v[0], v[3]);
  return 0;
}
