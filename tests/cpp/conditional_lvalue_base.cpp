struct Padding { int padding; };
struct Base {
  int value;
  Base(int v = 0) : value(v) {}
};
struct Derived : Padding, Base {
  Derived() : Base(7) {}
};

Base& pick(bool which, Base& base, Derived& derived) {
  return which ? base : derived;
}

int main() {
  Base base(3);
  Derived derived;
  if (&pick(false, base, derived) != static_cast<Base*>(&derived)) return 1;
  if (&pick(true, base, derived) != &base) return 2;
  pick(false, base, derived).value = 12;
  return derived.value != 12 || base.value != 3;
}
