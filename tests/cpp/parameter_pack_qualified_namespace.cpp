namespace ranges {
int value = 3;
template <typename T> struct Wrap { T value; };
}

template <typename... Values>
int sum_qualified(Values... values) {
  int total = ranges::value + (int)sizeof(ranges::Wrap<int>);
  ((total += values), ...);
  return total;
}

int main() {
  ranges::Wrap<int> value = { 7 };
  return value.value == 7 && sum_qualified(1, 2) == 10 ? 0 : 1;
}
