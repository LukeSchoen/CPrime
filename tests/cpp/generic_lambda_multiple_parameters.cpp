auto snapshot = [](auto value) { return value; };

template<class T> int relay(T value) {
  auto nested = [](auto item) {
    auto identity = [](auto inner) { return inner; };
    return identity(item);
  };
  return nested(value);
}

int main() {
  auto add = [](auto left, auto right) { return left + right; };
  auto packet = [](auto... values) { return 0; };
  auto identity = [](const auto& value) { return value; };
  return add(20, 22) == 42
      && add(0.5, 0.25) == 0.75
      && packet(1, 2, 3) == 0
      && identity(7) == 7
      && snapshot(9) == 9
      && relay(11) == 11 ? 0 : 1;
}
