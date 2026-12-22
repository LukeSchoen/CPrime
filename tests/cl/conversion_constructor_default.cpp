template <typename T>
struct Vec2 {
  T x, y;
};

template <typename T>
T Zero() {
  return 0;
}

template <typename T>
struct Vec3 {
  Vec3(const Vec2<T> &xy, const T &z = Zero<T>());
};

template <typename T>
Vec3<T>::Vec3(const Vec2<T> &xy, const T &z) {}

long Index(const Vec3<int> &position, const Vec2<int> &shape) {
  return 1;
}

long Index(const Vec2<int> &position, long width) {
  return 0;
}

int main() {
  Vec2<int> position = {1, 1};
  Vec2<int> shape = {2, 2};
  return (int)Index(position, shape) - 1;
}
