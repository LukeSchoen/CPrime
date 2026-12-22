// Non-type template parameters - `template <class T, int N>` - the other half
// of what `<array>` and `<integral_constant>` are built from.  A value argument
// is folded to a constant at the use site; in the instantiated body the
// parameter's name reads as that constant (an array bound, a returned value, a
// folded `static const` member).
extern "C" int printf(const char*, ...);

template <class T, int N>
struct Buf {
  T data[N];
  int size() const { return N; }
  static const int cap = N;
  T& at(int i) { return data[i]; }
};

// A value parameter used in a partial specialization's pattern:
// `E<true, T>` matches only a `true` first argument.
template <bool B, class T = void>
struct E { static const int v = 9; };
template <class T>
struct E<true, T> { static const int v = 1; };

// A non-type parameter that also drives an array bound in the body, and a
// computed member - the `integral_constant` shape.
template <int V>
struct Ic {
  static const int value = V;
  static const int doubled = V * 2;
};

static_assert(Buf<int, 3>::cap == 3, "cap is the argument");
static_assert(E<true, int>::v == 1, "the partial matches true");
static_assert(E<false, int>::v == 9, "the primary handles false");
static_assert(Ic<21>::doubled == 42, "a computed value member");

int main() {
  Buf<int, 3> b;
  b.at(0) = 7;
  b.at(2) = 9;
  printf("%d %d %d %d\n", b.size(), Buf<int, 3>::cap,
         (int)(sizeof(b.data) / sizeof(b.data[0])), b.at(0) + b.at(2));
  printf("%d %d %d\n", E<true, int>::v, E<false, int>::v, E<true>::v);
  printf("%d %d\n", Ic<21>::value, Ic<21>::doubled);
  return Buf<int, 3>::cap;
}
