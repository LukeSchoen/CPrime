// `std::declval<T>()`: a *declaration with no definition*, and the only thing it
// is for is an unevaluated operand - the question a detection idiom asks is the
// *type* of a call that must never be emitted, because there is no `T` to
// construct.  `declval` therefore exercises three things at once: a header
// template whose return type is written through `add_rvalue_reference`, the
// unevaluated-operand probe (`sizeof`/`decltype` over a call), and the rule that
// a reference sizes as its referent (`sizeof(int&&)` is `sizeof(int)`, not the
// pointer-sized reference).  Probes: `build/dv1.cpp`, `build/dv2.cpp`,
// `build/dv5.cpp`, `build/do1.cpp`.
#include <utility>
#include <type_traits>

extern "C" int printf(const char*, ...);

struct Container {
  int values[3];
  void fill(unsigned count, int value) {
    for (unsigned i = 0; i < count; ++i) values[i] = value;
  }
};

// The member-call shape the detection idiom is built from, without needing the
// partial-specialization machinery: the type of `declval<Container>().fill(1, 0)`
// is `void`, and it is read without calling anything.
static_assert(sizeof(decltype(std::declval<Container>().fill(1, 0))) == sizeof(void),
              "a member call through declval has the member's return type");
static_assert(sizeof(decltype(std::declval<int>())) == sizeof(int),
              "declval<int>() is an rvalue reference, which sizes as its referent");
static_assert(std::is_same<decltype(std::declval<Container&>()), Container&>::value,
              "declval<T&> is an lvalue of T");

int main() {
  Container container;
  container.fill(3, 7);
  printf("%d %d %d\n", container.values[0], container.values[2],
         (int)std::is_same<decltype(std::declval<Container>()), Container&&>::value);
  return 0;
}
