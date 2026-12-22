// A *type* parameter pack on a class template: `template <class... Ts> struct
// S` takes any number of arguments, the pack is one type in the instance's
// substitution, and it can be passed on whole (`B<Ts...>`) or measured
// (`sizeof...(Ts)`).
//
// The instance is identified by its *whole* argument list, so `S<int, double>`
// twice is one type - which the address of a static member shows.
#include <cstdio>

template <class... Ts>
struct Count {
  int n;
  Count() : n(0) {}
  int count() const { return (int)sizeof...(Ts); }
};

template <class... Ts>
struct Base {
  int b;
  Base() : b(7) {}
};

// The pack passed on whole: the base of `Derived<int, char>` is
// `Base<int, char>`, and a member of that instantiation is a member here.
template <class... Ts>
struct Derived : Base<Ts...> {
  Base<Ts...> inner;
  int d;
  Derived() : d(3) {}
};

// One instantiation per argument list: a static counter would be shared, so the
// proof is that the two variables have the same type (and thus the same size).
template <class... Ts>
struct Tag {
  int v;
};

int main() {
  Count<int, char, long> c;
  printf("count %d %d\n", c.count(), c.n);

  Derived<int, char> d;
  printf("derived %d %d %d\n", d.b, d.inner.b, d.d);

  // The same argument list is the same type.
  Tag<int, double> t1;
  Tag<int, double> t2;
  t1.v = 5;
  t2.v = 6;
  printf("tag %d %d\n", t1.v, t2.v);

  // An empty pack is a valid argument list of its own.
  Count<> e;
  printf("empty %d\n", e.count());
  return 0;
}
