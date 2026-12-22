// `if constexpr`: the condition is a constant expression and only the selected
// branch is compiled, so a branch may name something that exists for some
// instantiations only.  It is what makes an *index-selected* accessor possible
// together with a member function template with a non-type parameter
// (`t.get<0>()`) - the two mechanisms a `tuple`'s `get<I>` needs.
#include <cstdio>
#include <cstddef>

// Both branches are compiled only for the instantiation that takes them.
template <int N>
struct Pick {
  int value() {
    if constexpr (N == 0) {
      return 7;
    } else {
      return 9;
    }
  }
};

// The taken branch is `N == 0`, so the discarded branch's name - which does not
// exist here - is never looked up.
template <int N>
struct Guarded {
  int value() {
    if constexpr (N == 0) {
      return 11;
    } else {
      return absent_for_this_instantiation();
    }
  }
};

// A non-type member template parameter, `auto&` deduction, and `if constexpr`
// together select a member by index.
struct Pair {
  int a;
  double b;
  Pair() : a(0), b(0) {}
  template <std::size_t I>
  auto& get() {
    if constexpr (I == 0) {
      return a;
    } else {
      return b;
    }
  }
};

int main() {
  Pick<0> p0;
  Pick<1> p1;
  printf("pick %d %d\n", p0.value(), p1.value());

  Guarded<0> g;
  printf("guarded %d\n", g.value());

  Pair p;
  p.get<0>() = 5;
  p.get<1>() = 2.5;
  printf("pair %d %d\n", p.get<0>(), (int)(p.get<1>() * 2.0));
  return 0;
}
