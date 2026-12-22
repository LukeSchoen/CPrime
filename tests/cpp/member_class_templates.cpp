// A *member class template*: `template <class T> struct Inner { ... };` written
// inside a class.  Its instances are classes belonging to the enclosing class,
// and a member written inside another class template sees that template's
// parameters (`O2<U>::Box<T>` uses both T and U).  This is the shape
// `function<R(Args...)>::holder<F>` is written with.
#include <cstdio>

struct Outer {
  int base;
  template <class T> struct Inner {
    T v;
    T twice() const { return v + v; }
  };
};

template <class U>
struct O2 {
  U u;
  template <class T> struct Box {
    T v;
    U extra;
    int sum() const { return (int)(v + extra); }
  };
};

int main() {
  Outer::Inner<int> x;
  x.v = 5;
  std::printf("%d %d\n", x.twice(), x.v);

  O2<int> o;
  o.u = 7;
  // The nested template's instance is reached through the enclosing instance's
  // template-id, and its body resolves both T and the enclosing U.
  O2<int>::Box<int> b;
  b.v = 3;
  b.extra = 4;
  std::printf("%d\n", b.sum());
  return 0;
}
