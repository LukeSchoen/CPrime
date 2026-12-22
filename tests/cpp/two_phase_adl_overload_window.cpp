// A dependent call keeps the definition-time fallback and receives late class
// overloads through ADL.  More than 32 unrelated overloads in that namespace
// must not crowd the associated class's matching overload out of the table.
extern "C" int printf(const char*, ...);

template <class T>
struct Vec {
  T value;
};

template <class T>
int writeValue(const T*) {
  static_assert(false, "generic fallback instantiated");
}

struct Stream {
  template <class U>
  int write(const U* value) {
    return writeValue(value);
  }
};

template <class T>
int writeValue(const Vec<T>* value) {
  return (int)value->value + 1;
}

#define DECLARE_UNRELATED(n) \
  struct Unrelated##n {}; \
  template <int N> int writeValue(const Unrelated##n*);

DECLARE_UNRELATED(00)
DECLARE_UNRELATED(01)
DECLARE_UNRELATED(02)
DECLARE_UNRELATED(03)
DECLARE_UNRELATED(04)
DECLARE_UNRELATED(05)
DECLARE_UNRELATED(06)
DECLARE_UNRELATED(07)
DECLARE_UNRELATED(08)
DECLARE_UNRELATED(09)
DECLARE_UNRELATED(10)
DECLARE_UNRELATED(11)
DECLARE_UNRELATED(12)
DECLARE_UNRELATED(13)
DECLARE_UNRELATED(14)
DECLARE_UNRELATED(15)
DECLARE_UNRELATED(16)
DECLARE_UNRELATED(17)
DECLARE_UNRELATED(18)
DECLARE_UNRELATED(19)
DECLARE_UNRELATED(20)
DECLARE_UNRELATED(21)
DECLARE_UNRELATED(22)
DECLARE_UNRELATED(23)
DECLARE_UNRELATED(24)
DECLARE_UNRELATED(25)
DECLARE_UNRELATED(26)
DECLARE_UNRELATED(27)
DECLARE_UNRELATED(28)
DECLARE_UNRELATED(29)
DECLARE_UNRELATED(30)
DECLARE_UNRELATED(31)
DECLARE_UNRELATED(32)
DECLARE_UNRELATED(33)
DECLARE_UNRELATED(34)
DECLARE_UNRELATED(35)
DECLARE_UNRELATED(36)
DECLARE_UNRELATED(37)
DECLARE_UNRELATED(38)
DECLARE_UNRELATED(39)

#undef DECLARE_UNRELATED

int main() {
  Vec<int> value{ 8 };
  Stream stream;
  printf("%d\n", stream.write(&value));
  return 0;
}
