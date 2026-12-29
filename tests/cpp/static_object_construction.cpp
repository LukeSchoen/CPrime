// Static-storage objects that have to be constructed.  The fenced shapes are:
//   - a function-local constructor static with a later initialized static in the
//     same unit (the guard word was allocated four bytes and tested with a 64-bit
//     load, so the later `static int n = 7;` turned the guard non-zero and the
//     constructor never ran);
//   - a namespace-scope object of a class with a default constructor (no pending
//     initializer was registered at all, so the object stayed zeroed);
//   - the same for a class with a virtual function and no written constructor.
// The order of the two constructor calls is fixed: the namespace-scope object is
// built before `main`, the local static on its first execution.  The golden is
// recorded from cprime and `-Gate goldens` proves it against cpc.
#include <cstdio>

int constructions = 0;

struct R {
  int v;
  R() : v(42) { constructions = constructions + 1; std::printf("ctor\n"); }
};

int first() { static R r; return r.v; }
int later() { static int n = 7; return n; }

static R global_object;

struct V {
  int v;
  V() : v(5) {}
  virtual int f() { return v; }
};
V virtual_object;

int main() {
  int a = first();
  int b = later();
  int ok = 0;
  ok += (a == 42 && b == 7);
  ok += (global_object.v == 42);
  ok += (virtual_object.f() == 5);
  std::printf("%d %d %d %d\n", a, b, constructions, ok);
  return ok == 3 ? 0 : 1;
}
