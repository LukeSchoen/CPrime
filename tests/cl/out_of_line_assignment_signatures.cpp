struct Value {
  Value();
  Value(Value &&);
  const Value &operator=(const Value &);
  const Value &operator=(Value &&);
  int number;
};

Value::Value() : number(0) {}
Value::Value(Value &&other) : number(other.number) { other.number = 0; }

const Value &Value::operator=(const Value &other) {
  number = other.number;
  return *this;
}

const Value &Value::operator=(Value &&other) {
  number = other.number + 100;
  other.number = 0;
  return *this;
}

int main() {
  Value source;
  source.number = 3;
  Value target;
  target = source;
  if (target.number != 3) return 1;
  target = static_cast<Value &&>(source);
  return target.number == 103 ? 0 : 2;
}
