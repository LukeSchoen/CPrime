// A nested template-id closed by `>>` must leave the following reference for
// the enclosing parameter declarator.  Treating `&` as part of the inner type
// creates a second outer specialization whose argument is a pointer/reference.
extern "C" int printf(const char*, ...);

template <class T>
struct Box {
  T value;
  Box() : value() {}
  Box(const Box &other) : value(other.value) {}
};

template <class T>
struct Pair {
  T value;
  Pair() : value() {}
  Pair(const Pair &other) : value(other.value) {}
};

Pair<Box<int>> copyPair(Pair<Box<int>>& source) {
  return Pair<Box<int>>(source);
}

int main() {
  Pair<Box<int>> first;
  first.value.value = 13;
  Pair<Box<int>> second = copyPair(first);
  printf("%d\n", second.value.value);
  return second.value.value == 13 ? 0 : 1;
}
