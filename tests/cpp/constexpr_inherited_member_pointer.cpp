struct Value {
  int first;
  int second;
  constexpr int get_first() const { return first; }
  constexpr int get_second() const { return second; }
};

struct Padding { int padding; };
struct Derived : Padding, Value {};

constexpr bool checked() {
  Derived value{{3}, {4, 9}};
  int (Derived::*pointer)() const = &Value::get_first;
  pointer = &Value::get_second;
  bool equal = pointer == &Value::get_second;
  return equal && (value.*pointer)() == 9;
}

static_assert(checked());

int main() {
  Derived value{{3}, {4, 9}};
  int (Derived::*pointer)() const = &Value::get_second;
  if ((value.*pointer)() != 9) return 1;
  if (pointer != &Value::get_second) return 2;
  return checked() ? 0 : 3;
}
