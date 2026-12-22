// A `(` that names a type and is *not* a cast.  `(S(), 3)` is a parenthesised
// comma expression whose first operand is a temporary, and `(S())` is a
// parenthesised temporary - neither has a `)` where a cast would want one, and
// both are ordinary C++17.
//
// The cast branch used to demand `)` right after the type-id and diagnose the
// rest, and before that it faulted: a failed cast returned without writing the
// value it had been handed, and the operator that materialized that value read
// a type out of the stack slot (`enabled && (Guard(), 3)` was an access
// violation in one build and a diagnostic in another).  The construct is also
// the shape that exposed the conditional-temporary lifetime bug - a skipped
// operand must not destroy what it never built - so both operands are here.
#include <cstdio>

int live = 0;
int destroyed = 0;

struct S {
  int v;
  S(int i) : v(i) {
    live++;
    printf("+%d\n", v);
  }
  ~S() {
    live--;
    destroyed++;
    printf("-%d\n", v);
  }
};

int seven() { return 7; }

int main() {
  bool f = false;
  bool t = true;

  // The skipped operands build nothing and destroy nothing.
  f && (S(1), 3);
  printf("skip && (S(),3)  live=%d destroyed=%d\n", live, destroyed);
  t || (S(2), 3);
  printf("skip || (S(),3)  live=%d destroyed=%d\n", live, destroyed);

  // A taken chain builds both, and both die together at the end of the full
  // expression, newest first.
  t && (S(3), 3) && (S(4), 4);
  printf("taken && chain   live=%d destroyed=%d\n", live, destroyed);

  // A parenthesised comma expression's value is its right operand, and the
  // temporary in its left one dies at the end of the statement.
  int x = (S(5), seven());
  printf("x=%d live=%d destroyed=%d\n", x, live, destroyed);

  // The cast path still runs where the `)` really is there.
  long y = 41;
  printf("cast=%d\n", (int)y + 1);
  return 0;
}
