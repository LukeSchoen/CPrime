// Direct conversion operators win over inherited ones, and converting
// constructors keep declaration-order lookup.
extern "C" int printf(const char*, ...);

struct Base {
  operator int() const { return 40; }
};
struct Derived : Base {
  int value;
  operator int() const { return value; }
};
struct BaseOnly : Base {};

int pick(int) { return 1; }
int pick(double) { return 2; }

struct Target {
  int value;
  Target(int input) : value(input) {}
  Target(const Derived& input) : value(input.value + 1) {}
};

int main() {
  Derived d;
  d.value = 55;
  BaseOnly b;
  Target t = d;
  printf("%d %d %d\n", pick(d), pick(b), t.value);
  return 0;
}
