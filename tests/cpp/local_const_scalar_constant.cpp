struct Value { int number; };
constexpr int read(const Value& value) { return value.number; }

int main() {
  const int bound = 3;
  constexpr int direct = Value{7}.number;
  constexpr int call = read(Value{8});
  static_assert(bound == 3 && direct == 7 && call == 8);
  int values[bound] = {};
  return values[2];
}
