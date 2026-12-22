// A *function type* is a type, so a type-id can name one: `R(Args...)` is a
// template argument and the pattern of a partial specialization.  This is the
// shape `std::function<R(Args...)>` is written as.
#include <cstdio>

// A partial specialization whose pattern is a function type, with the
// parameters as a pack.
template <class T> struct fn;
template <class R, class... A> struct fn<R(A...)> {
  static int arity() { return (int)sizeof...(A); }
};

// The same shape reached through a template that already has a body, so the
// partial is a second home for the name rather than the only one.
template <class T> struct Tag { static int kind() { return 0; } };
template <class R, class... A> struct Tag<R(A...)> { static int kind() { return 1; } };

int takes(long, char) { return 0; }

int main() {
  std::printf("%d %d %d\n", fn<int(long, char)>::arity(),
              fn<void()>::arity(), Tag<int>::kind());
  std::printf("%d\n", Tag<int(long, char)>::kind());
  int (*fp)(long, char) = &takes;
  return fp(1, 2);
}
