struct FunctionFoo {
  static int foo() { return 0; }
};

struct DataFoo {
  int foo;
};

template <class T>
struct HasFoo {
  template <int T::*> struct Tester;
  template <class U> static char test(Tester<&U::foo>*);
  template <class U> static int test(...);
  static const bool value = sizeof(test<T>(0)) == sizeof(char);
};

static_assert(!HasFoo<FunctionFoo>::value);
static_assert(HasFoo<DataFoo>::value);

int main() { return 0; }
