// Dependent names - what a template body may write about a type it does not know
// yet.  All of it is resolved through the active substitution when the body is
// replayed: `T()` value-initializes, `T(x)` converts, `T::member` reaches a
// static member of the instantiated class, and `this->member` reaches a member
// of a dependent base.
#include <cstdio>

template <class T>
struct Box {
  T value;
  static const int width = 4;
  static int twice(int v) { return v * 2; }
  T get() const { return value; }
  T zero() const {
    T z = T();          // value-initialize a type we do not know yet
    return z;
  }
  T from_int(int v) const { return T(v); }   // a dependent conversion
  int width_of() const { return Box::width; }
  int via_static() const { return Box::twice(width); }
};

// A dependent class-template name: `Wrap2<T>::box` is a member of an
// instantiation, and `Box<T>::width` is a static member of one.
template <class T>
struct Wrap2 {
  Box<T> box;
  int width_of() const { return Box<T>::width; }
};

template <class T>
struct Wrap : Box<T> {
  T twice_value() { return this->get() * 2; }   // a dependent base member
  T zeroed() { return this->zero(); }
};

template <class T>
T pick(T a, T b) {
  return a < b ? b : a;
}

int main() {
  Box<int> b;
  b.value = 5;
  printf("%d %d %d\n", b.get(), b.zero(), b.from_int(9));
  printf("%d %d\n", b.width_of(), b.via_static());

  Wrap<int> w;
  w.value = 6;
  printf("%d %d\n", w.twice_value(), w.zeroed());

  Wrap2<int> w2;
  w2.box.value = 8;
  printf("%d %d\n", w2.box.get(), w2.width_of());

  printf("%d %d\n", pick(3, 9), pick(9, 3));
  return 0;
}
