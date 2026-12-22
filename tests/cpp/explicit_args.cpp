// Explicit template arguments on a function call: `f<T>(x)`, `f<T, N>(x)`.
//
// Before this, only a class template's temporary (`Box<int>(1)`) could be
// written with an argument list; a *function* template call had to deduce every
// parameter.  The explicit arguments seed the substitution and the call's
// argument types supply the rest, so `narrow<int>(3.9)` writes the return type
// while the parameter is still deduced, and `ns::pick<T>(...)` has to see the
// whole overload set of the name - not just the first member that matched.
#include <cstdio>

// A type parameter given explicitly.
template <class T>
T larger(T a, T b) { return a > b ? a : b; }

// A non-type parameter given explicitly, alongside a type parameter.
template <class T, int N>
T scaled(T v) { return v * N; }

// One parameter written, one deduced: the return type is spelled out and the
// argument still converts.
template <class T, class U>
T narrow(U u) { return (T)u; }

// A bare non-type parameter, called with the value written out.
template <int N>
int square() { return N * N; }

// A written argument list that is a *reference* keeps the written `T&`: the
// call's argument must not re-deduce T (which would drop the candidate), so
// `identity<int&>(n)` returns n itself as an lvalue.
template <class T>
T& identity(T& x) { return x; }

// The overload set of the qualified name decides: the explicit argument count
// picks the one-parameter template, and the deduced type picks the two.
namespace ns {

template <class T>
int pick() { return 1; }

template <class T, class A1>
int pick(A1 a) { return 2 + (int)a; }

template <class T>
struct Holder {
  T v;
  Holder(T x) : v(x) {}
};

// A template in a namespace whose signature names another member of that
// namespace: the replay has to run where the template was declared.
template <class T>
Holder<T> hold(T v) { return Holder<T>(v); }

}  // namespace ns

int main() {
  printf("%d\n", larger<int>(3, 7));
  printf("%d\n", scaled<int, 5>(6));
  printf("%d\n", narrow<int>(3.9));
  printf("%d\n", square<4>());
  int n = 3;
  int& ir = identity<int&>(n);
  ir = n + 4;
  printf("%d\n", n);
  printf("%d\n", ns::pick<int>());
  printf("%d\n", ns::pick<int>(10));
  ns::Holder<int> h = ns::hold<int>(9);
  printf("%d\n", h.v);
  return 0;
}
