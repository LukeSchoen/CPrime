template <class T>
struct Detect {
  typedef char Yes;
  struct No {
    char bytes[2];
  };

  template <class U>
  static Yes test(int);
  template <class>
  static No test(...);

  enum { value = sizeof(test<T>(0)) == sizeof(Yes) };
  enum { after = 7 };
};

struct Value {};

static_assert(Detect<Value>::value, "member template lookup during replay");
static_assert(Detect<Value>::after == 7, "members after the enum remain indexed");

int main() {
  return 0;
}
