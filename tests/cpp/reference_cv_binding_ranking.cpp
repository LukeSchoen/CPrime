template<class T> int choose(T&) { return 1; }
template<class T> int choose(const T&) { return 2; }

struct Base { int value; };
struct Derived : Base {};
int converted(Base&) { return 3; }
int converted(const Base&) { return 4; }

int main() {
  int mutable_value = 0;
  const int constant_value = 0;
  if (choose(mutable_value) != 1 || choose(constant_value) != 2) return 1;
  Derived derived;
  const Base& constant_base = derived;
  return converted(derived) != 3 || converted(constant_base) != 4;
}
