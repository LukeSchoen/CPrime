struct RefBox {
  explicit RefBox(int& value) : reference(value) {}
  int& reference;
};

int main() {
  int value = 1;
  RefBox box(value);
  box.reference = 7;
  return value != 7;
}
