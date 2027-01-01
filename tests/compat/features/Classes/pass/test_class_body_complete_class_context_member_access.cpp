/* A class body is a complete-class context: a static data member's
   initializer, a noexcept-specifier and a default argument belong to the
   class, so a private or protected member function template of that class is
   reachable there.  The instantiated member was checked against no class at
   all and reported `member function 'test' is inaccessible`, which is what
   stopped the consumer probe at boost::is_convertible's
   `is_convertible_basic_impl<From, To, false>`. */
// EXPECT_EXIT: 0

struct Probe {
private:
  template <class F> static int test(F) { return 0; }

public:
  static const bool value = sizeof(test(0)) == sizeof(int);
  int f() noexcept(sizeof(test(0)) == sizeof(int)) { return 1; }
  int g(int n = (int)sizeof(test(0))) { return n; }
};

template <class T> struct Templated {
private:
  template <class F> static int test(F) { return 0; }

public:
  static const bool value = sizeof(test(0)) == sizeof(int);
};

struct Base {
protected:
  template <class F> static int test(F) { return 0; }
};

struct Derived : Base {
  static int call() { return sizeof(test(0)) == sizeof(int) ? 1 : 0; }
};

int main() {
  Probe probe;
  if (!Probe::value) return 1;
  if (!Templated<int>::value) return 2;
  if (probe.f() != 1) return 3;
  if (probe.g() != 4) return 4;
  if (Derived::call() != 1) return 5;
  return 0;
}
