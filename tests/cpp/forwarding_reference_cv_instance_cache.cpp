struct Value { int value; };

int category(Value&) { return 1; }
int category(const Value&) { return 2; }

template <class T>
int relay(T&& value) { return category(value); }

int main() {
  Value mutable_value{1};
  const Value const_value{2};
  return relay(mutable_value) != 1
      || relay(const_value) != 2
      || relay(mutable_value) != 1;
}
