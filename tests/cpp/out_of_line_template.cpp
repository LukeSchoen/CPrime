// Out-of-line member definitions of a class template:
// `template <class T> Ret C<T>::f(args) { ... }`.
//
// The declaration's tokens are captured whole and replayed once per
// instantiation with the arguments bound, against the members that
// instantiation's own body replay just declared - an in-class body written
// outside the braces.  A constructor loses its member-initializer list to
// nothing: `C<T>::C(T v) : x(v) { ... }` is replayed with the same
// initializer machinery an in-class one uses.  A destructor makes the replay
// observable: the live count only balances if the instantiated body ran.
#include <cstdio>

int live = 0;

template <class T>
class Box {
public:
  Box();
  Box(T v);
  ~Box();
  T get() const;
  T twice() const;
  Box shifted(T d) const;
  const T& ref() const;
  T x;
};

template <class T>
Box<T>::Box() : x(0) { live++; }

template <class T>
Box<T>::Box(T v) : x(v) { live++; }

template <class T>
Box<T>::~Box() { live--; }

template <class T>
T Box<T>::get() const { return x; }

template <class T>
T Box<T>::twice() const { return x + x; }

template <class T>
Box<T> Box<T>::shifted(T d) const { return Box(x + d); }

template <class T>
const T& Box<T>::ref() const { return x; }

// Two type parameters, so the definition's own template-id carries both.
template <class A, class B>
class Pair {
public:
  Pair(A a, B b);
  A first() const;
  B second() const;
  A a;
  B b;
};

template <class A, class B>
Pair<A, B>::Pair(A p, B q) : a(p), b(q) {}

template <class A, class B>
A Pair<A, B>::first() const { return a; }

template <class A, class B>
B Pair<A, B>::second() const { return b; }

int main() {
  Box<int> a;
  Box<int> b(21);
  printf("%d %d %d\n", a.get(), b.get(), b.twice());
  Box<int> s = b.shifted(4);
  printf("%d %d\n", s.get(), b.ref());
  Pair<int, double> p(3, 2.5);
  printf("%d %.1f\n", p.first(), p.second());
  printf("live=%d\n", live);
  return b.twice() - 42;
}
