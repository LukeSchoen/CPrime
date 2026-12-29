// A namespace-scope object built by a constructor: `P g(5);`, `P g{7};` and
// `P g = P(9);` (elided).  The bytes are built by a synthesised `__cprime_init`
// that `_start` runs before main, and the destructors by `__cprime_fini` after it
// returns - in reverse order of construction.
extern "C" int printf(const char*, ...);

struct P {
  int x;
  P(int v) : x(v) { printf("ctor %d\n", v); }
  P(const P& o) : x(o.x) { printf("copy %d\n", o.x); }
  ~P() { printf("dtor %d\n", x); }
};

P g1(5);
P g2{7};
P g3 = P(9);

// The initializer does not have to be a constructor call: a *scalar* built by a
// call, a scalar that reads an earlier global, and an aggregate with a run-time
// element all move to `.bss` and are built before main in declaration order.
int observed() { printf("observed\n"); return 11; }
int scalar = observed();
int base = 4;
int scaled = base * 2;

struct Agg { int a; int b; };
Agg agg = { base, scaled + 1 };

int total() { return g1.x + g2.x + g3.x; }

int main() {
  printf("%d %d %d\n", g1.x, g2.x, g3.x);
  printf("%d\n", total());
  printf("%d %d %d %d\n", scalar, scaled, agg.a, agg.b);
  return 0;
}
