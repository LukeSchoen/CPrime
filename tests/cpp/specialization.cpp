// Explicit class specialization - the shape `<type_traits>` is built from - and
// static const members used as constants.
extern "C" int printf(const char*, ...);

template <class T>
struct IsInt { static const bool value = false; };
template <>
struct IsInt<int> { static const bool value = true; };

template <class T>
struct Size { static const int value = 0; };
template <>
struct Size<int> { static const int value = 4; };
template <>
struct Size<double> { static const int value = 8; };

// A specialization with its own data member and constructor.
template <class T>
struct Box {
  T v;
  Box(T x) { v = x; }
  T get() const { return v; }
};
template <>
struct Box<int> {
  int doubled;
  Box(int x) { doubled = x * 2; }
  int get() const { return doubled; }
};

static_assert(IsInt<int>::value, "int is integral");
static_assert(!IsInt<double>::value, "double is not");
static_assert(Size<int>::value == 4, "int is four bytes");
int sizes[Size<double>::value == 8 ? 3 : 1];

int main() {
  Box<int> b(21);
  printf("%d %d %d %d %d\n", (int)IsInt<int>::value, (int)IsInt<double>::value,
         Size<int>::value, Size<double>::value, b.get());
  printf("%d\n", (int)(sizeof(sizes) / sizeof(sizes[0])));
  return b.get();
}
