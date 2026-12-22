// Class templates: one record type per argument list, its members parsed once
// per instantiation and its member bodies emitted from the queue.  A function
// template can deduce through a class-template parameter.
extern "C" int printf(const char*, ...);

namespace imported_template {
  template <bool B>
  struct Value {
    Value() : value(B) {}
    bool value;
  };
}
namespace imported_target {
  using ::imported_template::Value;
}

template <class T>
struct Box {
  T value;
  Box(T v) { value = v; }
  T get() const { return value; }
  void set(T v) { value = v; }
};

template <class T>
struct Pair {
  T a;
  T b;
  T sum() const { return a + b; }
};

template <class T>
T addbox(Box<T> b, T k) { return b.get() + k; }

template <class T>
Box<T> shift(Box<T> b, T d) { Box<T> r(b.get() + d); return r; }

template <class T>
T twice(T v) { return v + v; }

int main() {
  imported_target::Value<true> imported;
  if (!imported.value) return 1;
  Box<int> bi(5);
  Box<double> bd(2.5);
  bi.set(7);

  Pair<int> p;
  p.a = 3;
  p.b = 4;

  Box<int> sh = shift(bi, 100);

  printf("%d %f %d %d\n", bi.get(), bd.get(), p.sum(), addbox(bi, 10));
  printf("%d\n", sh.get());
  printf("%d %f\n", twice(bi.get()), twice(bd.get()));
  return bi.get();
}
