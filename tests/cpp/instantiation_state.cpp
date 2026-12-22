// A class-template *instance* is replayed from the template's own tokens, and
// two pieces of parser state must not travel in or out of that replay.
//
// The injected-class-name has to name the *instance*: `Box(const Box&)` is a
// real copy constructor, and it has to be one wherever the instance is built -
// including from inside another template's member body.
//
// A `>>` that closed the *caller's* template-argument list must not still be
// owed when the body is read, or `Nested<Nested<int>>` fails to instantiate the
// inner template unless something else instantiated it first.
extern "C" int printf(const char*, ...);

template <class T>
struct Box {
  T value;
  Box() { value = T(); }
  Box(const Box& other) { value = other.value; }   // injected-class-name `Box`
  Box(int v) { value = (T)v; }
  T get() const { return value; }
};

template <class T>
struct Holder {
  int run() {
    Box<int> one(3);
    Box<int> two(one);
    return two.get();
  }
};

template <class T>
struct Nested {
  int n;
  Nested() { n = 0; }
  Nested(const Nested& other) { n = other.n; }
};

int main() {
  Holder<int> h;
  printf("%d\n", h.run());

  // Nothing instantiated `Nested<int>` first, so the outer argument list's `>>`
  // is still pending when the inner template's body is replayed.
  Nested<Nested<int>> inner;
  inner.n = 5;
  Nested<Nested<int>> outer(inner);
  printf("%d\n", outer.n);
  return 0;
}
