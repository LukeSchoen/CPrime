// EXPECT_EXIT: 0
// `new T` inside a template reported `new requires a complete element type`
// whenever a class template specialization supplied T, even though that
// specialization was complete: the allocated type's layout is deferred until
// the type is materialized, and the new expression measured it without asking
// for the layout.  Neither shape below touches the specialization before the
// new, so the layout is still pending when the allocator runs;
// std::wstring_convert holding `new Codecvt()` is the shape that found it.
template<class E> struct box {
  E value;
};

template<class T> T* allocate_one() {
  return new T();
}

template<class Codecvt> struct holder {
  Codecvt* owned;
  holder() : owned(new Codecvt()) {}
  ~holder() { delete owned; }
};

int main() {
  box<int>* one = allocate_one<box<int> >();
  if (!one) return 1;
  box<int>* two = allocate_one<box<int> >();
  if (!two || two == one) return 2;
  delete two;
  delete one;

  holder<box<int> > held;
  if (!held.owned) return 3;
  return 0;
}
