template<class... T> struct List {};

template<class A, class B> struct append {};
template<template<class...> class L1, class... T1,
         template<class...> class L2, class... T2>
struct append<L1<T1...>, L2<T2...> > {
  using type = L1<T1..., T2...>;
};

template<class T> struct size;
template<class... T> struct size<List<T...> > {
  enum { value = sizeof...(T) };
};

int main() {
  return size<append<List<int>, List<char> >::type>::value != 2;
}
