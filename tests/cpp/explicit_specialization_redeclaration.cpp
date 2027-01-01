#include <cstdio>

template <class T>
struct Box {
  static constexpr int value = 1;
};

template <>
struct Box<char>;

template <>
struct Box<char> {
  static constexpr int value = 2;
};

int main() {
  std::printf("%d %d\n", Box<int>::value, Box<char>::value);
  return Box<int>::value != 1 || Box<char>::value != 2;
}
