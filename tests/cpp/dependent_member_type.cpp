// A member named through a *template parameter*: `typename T::value_type` in a
// return type and a local declaration, and `T::value_type` as a member type.  At
// definition time T has no members to look up, so the type is a placeholder; a
// replay with T bound resolves the name against the real class.
extern "C" int printf(const char*, ...);

struct Box {
  typedef int value_type;
  value_type v;
  value_type get() const { return v; }
};

template <class T>
typename T::value_type read(const T& t) { return t.get(); }

template <class T>
struct Wrapper {
  T inner;
  typename T::value_type first() const { return inner.get(); }
};

int main() {
  Box b; b.v = 42;
  Wrapper<Box> w; w.inner.v = 7;
  printf("%d %d\n", (int)read(b), (int)w.first());
  return read(b) == 42 && w.first() == 7 ? 0 : 1;
}
