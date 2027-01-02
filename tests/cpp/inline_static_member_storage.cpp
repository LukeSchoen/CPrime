struct Counter {
  static inline int value = 5;
};

template<class T>
struct Holder {
  static inline T value{7};
};

int main() {
  if (Counter::value != 5) return 1;
  Counter::value = 8;
  if (&Counter::value == 0 || Counter::value != 8) return 2;
  if (Holder<int>::value != 7) return 3;
  Holder<int>::value = 9;
  return Holder<int>::value == 9 ? 0 : 4;
}
