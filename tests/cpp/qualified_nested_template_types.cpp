#include <cstdio>

namespace N {
template <class T>
struct Outer {
  int tag;
  template <int Value>
  struct Inner {
    int read() const { return Value + (int)sizeof(T); }
  };
};
}

template struct N::Outer<char>;
template struct N::Outer<int>::Inner<2>;
template class ::N::Outer<long>;

int main() {
  N::Outer<int>::Inner<2> value;
  std::printf("%d %d\n", value.read(), (int)sizeof(N::Outer<long>));
  return value.read() != 6 || sizeof(N::Outer<long>) != sizeof(int);
}
