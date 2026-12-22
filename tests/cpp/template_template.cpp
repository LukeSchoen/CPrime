// A *template template* parameter: 	emplate <template <class> class TT>.
// TT<Args> instantiates whatever template the argument names, the argument may
// be a variadic template, an alias template, or another parameter, and the
// parameter is visible to a member template that uses the enclosing class's
// parameters.
extern "C" int printf(const char*, ...);

template<class T> struct Wrapper { T v; };
template<class T> struct Other { T w; };
template<class... Ts> struct Pack { int n; };
template<class T> using Alias = Wrapper<T>;

template<template<class> class TT> struct Use { TT<int> x; };
template<template<class> class TT, class U> struct Use2 { TT<U> y; };
template<template<class...> class L> struct Variadic { L<int, char> p; };
template<template<class> class TT> struct WithMember {
  template<class U> int make(U u) { TT<U> t; t.v = (int)u; return t.v; }
};

int main() {
  Use<Wrapper> a; a.x.v = 4;
  Use<Alias> b; b.x.v = 5;
  Use2<Other, char> c; c.y.w = 7;
  Variadic<Pack> d; d.p.n = 6;
  WithMember<Wrapper> e;
  printf("%d %d %d %d %d\n", a.x.v, b.x.v, (int)c.y.w, d.p.n, e.make(9));
  return 0;
}
