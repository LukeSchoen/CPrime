struct Value {
  template <class T>
  int operator=(T) { return 1; }
};

template <>
int Value::operator=<int>(int value) { return value + 1; }

int main() {
  Value value;
  int result = (value = 41);
  return result != 42;
}
