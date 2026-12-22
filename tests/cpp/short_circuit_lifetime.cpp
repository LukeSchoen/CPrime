// A temporary built inside a *conditional* operand - the right side of `&&`/
// `||`, an arm of `?:` - exists only on the path that ran the operand.  The
// destructor must not run when the operand was skipped: the object was never
// constructed, and destroying it frees storage that was never allocated (the
// live count went negative, and the destructor ran on whatever the slot held).
//
// The destroy still lands at the end of the full expression, which is where the
// standard puts it - so a taken operand's temporaries die together, newest
// first, and not one per operand.  Every statement here is a full-expression on
// its own; a temporary in an `if` condition remains a separate open case.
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

S g(int i) { return S(i); }

static void nested_or() {
  for (int i = 0; i < 2; ++i) {
    bool outer = i != 0;
    outer || (true && (g(7).v == 7));
  }
}

int main() {
  bool f = false;
  bool t = true;

  // A skipped right operand builds nothing and destroys nothing.
  f && (g(1).v == 1);
  printf("skipped-and live=%d destroyed=%d\n", live, destroyed);

  // The same on the `||` side: the true left operand decides it alone.
  t || (g(2).v == 2);
  printf("skipped-or  live=%d destroyed=%d\n", live, destroyed);

  // A taken operand builds both objects, and both temporaries die together at
  // the end of the full expression, newest first.
  t && (g(3).v == 3) && (g(4).v == 4);
  printf("taken-and   live=%d destroyed=%d\n", live, destroyed);

  // A conditional arm: only the arm that ran builds anything.
  int c = 0;
  c ? (g(5).v == 5) : (g(6).v == 6);
  printf("ternary     live=%d destroyed=%d\n", live, destroyed);

  // Prime a reused stack frame so the nested flag holds 1, then short-circuit
  // the outer operand.  Cleanup must test the outer flag before the inner one;
  // reading the stale inner flag would destroy an object this call never made.
  nested_or();
  printf("nested      live=%d destroyed=%d\n", live, destroyed);
  return 0;
}
