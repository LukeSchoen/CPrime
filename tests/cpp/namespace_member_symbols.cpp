// The namespace chain is part of a member symbol.  It was not: `pfx` was the
// class's bare tag - plus the enclosing class prefix when nested - so two
// namespaces with a same-named class and a same-named member function were given
// one symbol and the compiler answered `a function is defined twice` against a
// program cpc accepts (`build/mgr-ns.cpp`).  The fix folds
// `ns_syms[0..ns_depth-1]` into the prefix, innermost first.  This case fences
// that for a member function **and** for a static member function, since the two
// go through neighbouring naming paths.  (A member *template* defined out of
// class is the separate `only function templates are built yet` debt, probe
// tests/cpp/namespace_member_symbols.cpp:21, and is not asserted here.)
// The golden is recorded from cpc.
#include <cstdio>

namespace alpha {
struct Same {
  int value;
  int member();
  static int shared();
};
int Same::member() { return 1; }
int Same::shared() { return 3; }
}  // namespace alpha

namespace beta {
struct Same {
  int value;
  int member();
  static int shared();
};
int Same::member() { return 2; }
int Same::shared() { return 4; }
}  // namespace beta

int main() {
  alpha::Same a;
  beta::Same b;
  int ok = 0;
  ok += (a.member() == 1 && b.member() == 2);
  ok += (alpha::Same::shared() == 3 && beta::Same::shared() == 4);
  std::printf("%d\n", ok);
  return ok == 2 ? 0 : 1;
}
