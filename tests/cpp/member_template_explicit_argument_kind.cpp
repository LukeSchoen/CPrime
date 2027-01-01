struct Base {
  template <class T>
  int select() { return 1; }
  template <int N>
  int select() { return 2 + N; }
};

struct Derived : Base {
  using Base::select;
  template <int N>
  int select() { return 4 + N; }
};

int main() {
  Base base;
  Derived derived;
  return base.select<int>() != 1 || base.select<1>() != 3
      || derived.select<int>() != 1 || derived.select<1>() != 5;
}
