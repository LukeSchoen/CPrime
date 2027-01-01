constexpr int change(int &value) {
  value += 3;
  return value;
}

template <class T>
struct Trait {
  static constexpr bool value = false;
};

template <class T>
struct ShortCircuitTrait {
  static constexpr bool value =
      true || Trait<T>::value || !Trait<T*>::value;
};

static_assert(ShortCircuitTrait<int>::value);

constexpr int run() {
  int value = 4;
  bool first = false && change(value);
  bool second = true || change(value);
  return first || !second ? 0 : value;
}

static_assert(run() == 4);

int main() {
  return run() != 4;
}
