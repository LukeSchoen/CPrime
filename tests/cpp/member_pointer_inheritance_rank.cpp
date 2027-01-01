struct Base { int value; };
struct Middle : Base {};
struct Leaf : Middle {};

int select(int Middle::* member) {
  Middle object;
  object.value = 7;
  return object.*member;
}

int select(int Leaf::*) { return 99; }

int main() {
  int Base::* member = &Base::value;
  return select(member) != 7;
}
