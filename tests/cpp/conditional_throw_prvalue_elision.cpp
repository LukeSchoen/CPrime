int alive;

struct Value {
  int number;
  const Value* self;
  Value(int n) : number(n), self(this) { ++alive; }
  Value(const Value&) = delete;
  Value(Value&&) = delete;
  ~Value() { --alive; }
};

int exercise(bool present) {
  try {
    const Value& value = present ? Value(7) : throw 9;
    return value.number == 7 && value.self == &value && alive == 1 ? 0 : 1;
  } catch (int n) {
    return !present && n == 9 && alive == 0 ? 0 : 2;
  }
}

int main() {
  return exercise(true) || exercise(false);
}
