// A mem-initializer selects a class constructor by argument conversion, not by
// arity order.
#include <cstdio>

struct Size {
  int x;
  int y;
};

template <typename T>
struct Array {
  Array(int, int) : value(-1) {}
  Array(const T*, const Size&) : value(-2) {}
  Array(const Size&, const T&) : value(10) {}

  int value;
};

struct Finder {
  Finder(const Size& size) : first(size, 0), second(size, 1) {}

  Array<int> first;
  Array<long> second;
};

int main() {
  Size size = {2, 4};
  Finder finder(size);
  std::printf("%d %d\n", finder.first.value, finder.second.value);
  return finder.first.value == 10 && finder.second.value == 10 ? 0 : 1;
}
