struct Base {
  struct Item { int value; };
};

struct Derived : Base {
  void Item();
  struct Item stored;
  int read();
};

int Derived::read() {
  struct Item local = {4};
  return local.value + stored.value;
}

int main() {
  Derived value;
  value.stored.value = 6;
  return value.read() != 10;
}
