// A used cv-qualified class-template member must mirror its sibling body, and
// move-constructor selection must stay stable across repeated defer drains.
#define clCPC 1
extern "C" int printf(const char*, ...);

template <class T> struct Box {
  T v;
  Box(T x) : v(x) {}
  Box(const Box& o) : v(o.v + 100) {}
  Box(Box&& o) : v(o.v + 200) {}
  T get() { return v + 2; }
  T get() const { return v + 1; }
  T nonconst_chain() { return get(); }
  T const_chain() const { return get(); }
};

int main() {
  Box<int> a(3);
  const Box<int>& ca = a;
  Box<int> source(10);
  Box<int> moved(static_cast<Box<int>&&>(source));
  printf("%d %d %d %d %d %d\n", a.get(), ca.get(), a.nonconst_chain(),
         ca.const_chain(), moved.v, moved.get());
  return 0;
}
