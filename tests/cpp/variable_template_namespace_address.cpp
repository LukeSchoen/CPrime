namespace first {
  template<class T> constexpr int value = 1;
}

namespace second {
  template<class T> constexpr int value = 2;
}

int main() {
  if (first::value<int> != 1 || second::value<int> != 2) return 1;
  if (&first::value<int> == &second::value<int>) return 2;
  if (*&first::value<int> != 1 || *&second::value<int> != 2) return 3;
  return 0;
}
