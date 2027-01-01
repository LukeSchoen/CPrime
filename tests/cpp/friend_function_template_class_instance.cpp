namespace example {
template <int N> struct Value {
  template <typename T> friend int combine(Value, T value) {
    return N + value;
  }
};
}

int main() {
  return combine(example::Value<3>(), 5) == 8
      && combine(example::Value<7>(), 2) == 9 ? 0 : 1;
}
