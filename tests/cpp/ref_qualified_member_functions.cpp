struct Value {
  int pick() & { return 1; }
  int pick() const & { return 2; }
  int pick() && { return 3; }
  int operator~() const &;
  int operator~() &&;
};

int Value::operator~() const & { return 4; }
int Value::operator~() && { return 5; }

int main() {
  Value value;
  const Value constant;
  if (value.pick() != 1 || constant.pick() != 2) return 1;
  if (Value().pick() != 3) return 2;
  if (static_cast<Value &&>(value).pick() != 3) return 3;
  return ~value == 4 && ~Value() == 5 ? 0 : 4;
}
