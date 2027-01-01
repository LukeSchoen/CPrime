int attempts;

struct Value {
  int number;
  explicit Value(int value) : number(value) {
    if (value == 7 && attempts++ == 0) throw 23;
  }
  Value(const Value&) = delete;
};

Value &braced() {
  static Value value{5};
  return value;
}

Value &retry() {
  static Value value(7);
  return value;
}

int main() {
  if (braced().number != 5) return 1;
  try {
    retry();
    return 2;
  } catch (int error) {
    if (error != 23) return 3;
  }
  return retry().number == 7 && attempts == 2 ? 0 : 4;
}
