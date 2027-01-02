int main() {
  int value = 5;
  auto outer = [value]() {
    auto inner = [value]() { return value; };
    return inner();
  };
  if (outer() != 5) return 1;
  auto outer_ref = [&value]() {
    auto inner = [&value]() { return ++value; };
    return inner();
  };
  return outer_ref() == 6 && value == 6 ? 0 : 2;
}
