struct Text {
  Text() : value(0) {}
  explicit Text(int v) : value(v) {}
  char storage[16];
  int value;
};

Text operator+(const Text &left, const Text &right) {
  return Text(left.value + right.value);
}

Text Build(const Text &value) {
  return Text(2) + value;
}

int main() {
  Text value(40);
  return Build(value).value == 42 ? 0 : 1;
}
