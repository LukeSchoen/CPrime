// Default arguments are evaluated when a base or member subobject is
// default-constructed.  Calling the constructor without filling its omitted
// register arguments leaves the parameter with whatever value was left there.
extern "C" int printf(const char *, ...);

struct Base {
  int value;
  Base(int v = 40) : value(v) {}
};

struct Derived : Base {};

struct Holder {
  Base member;
};

int main() {
  Derived derived;
  Holder holder;
  printf("%d %d\n", derived.value, holder.member.value);
  return derived.value == 40 && holder.member.value == 40 ? 0 : 1;
}
