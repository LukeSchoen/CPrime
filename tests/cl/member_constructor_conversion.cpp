struct Size {
  int x;
  int y;
};

template <typename T>
struct Array {
  Array(int, int) {}
  Array(const T *, const Size &) {}
  Array(const Size &, const T &) : size(10) {}

  int size;
};

struct Finder {
  Finder(const Size &size)
    : values(size, 0), other(size, 1) {}

  Array<int> values;
  Array<long> other;
};

int main() {
  Size size = {2, 4};
  Finder finder(size);
  return finder.values.size == 10 && finder.other.size == 10 ? 0 : 1;
}
