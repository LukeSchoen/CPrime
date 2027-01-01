struct Value {};

constexpr Value make_value() { return Value{}; }

int main() {
  static_assert(__is_same(decltype(make_value()), Value), "constexpr return");
  return 0;
}
