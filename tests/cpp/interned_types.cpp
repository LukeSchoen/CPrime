// Compound types are interned, so a `char*` written in one place is the *same*
// type as a `char*` written in another.  Without that, a specialization on a
// pointer or reference could never be found, because each parse built a fresh
// type and identity is pointer equality.
extern "C" int printf(const char*, ...);

template <class T>
struct Kind { static const int value = 0; };
template <>
struct Kind<int> { static const int value = 1; };
template <>
struct Kind<char*> { static const int value = 2; };
template <>
struct Kind<unsigned char*> { static const int value = 3; };
template <>
struct Kind<int&> { static const int value = 4; };
template <>
struct Kind<double*> { static const int value = 5; };
template <>
struct Kind<char**> { static const int value = 6; };

static_assert(Kind<int>::value == 1, "int");
static_assert(Kind<char*>::value == 2, "char*");
static_assert(Kind<unsigned char*>::value == 3, "unsigned char*");
static_assert(Kind<int&>::value == 4, "int&");
static_assert(Kind<double*>::value == 5, "double*");
static_assert(Kind<char**>::value == 6, "char**");
static_assert(Kind<float>::value == 0, "the primary");

// A function template deduces through the same interned types.
template <class T>
Kind<T> kindOf(T) { return Kind<T>(); }

int main() {
  char* p = 0;
  unsigned char* u = 0;
  int x = 0;
  int& r = x;
  double* d = 0;
  char** pp = &p;
  printf("%d %d %d %d %d %d %d\n", Kind<int>::value, Kind<char*>::value,
         Kind<unsigned char*>::value, Kind<int&>::value, Kind<double*>::value,
         Kind<char**>::value, Kind<float>::value);
  printf("%d\n", (int)(p == 0) + (int)(u == 0) + (int)(d == 0) + (int)(pp != 0) + r);
  return 0;
}
