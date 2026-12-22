// `const` written on a *type* is part of the type: `const char*` is not
// `char*`.  It was discarded, so a specialization that differed only in pointee
// const could not be told apart - the one place in the model that could accept
// and then answer wrongly.
extern "C" int printf(const char*, ...);

template <class T>
struct Kind { static const int value = 0; };
template <> struct Kind<char*>       { static const int value = 1; };
template <> struct Kind<const char*> { static const int value = 2; };
template <> struct Kind<int*>        { static const int value = 3; };
template <> struct Kind<const int*>  { static const int value = 4; };
template <> struct Kind<int&>        { static const int value = 5; };
template <> struct Kind<const int&>  { static const int value = 6; };

static_assert(Kind<char*>::value == 1, "char*");
static_assert(Kind<const char*>::value == 2, "const char*");
static_assert(Kind<int*>::value == 3, "int*");
static_assert(Kind<const int*>::value == 4, "const int*");
static_assert(Kind<int&>::value == 5, "int&");
static_assert(Kind<const int&>::value == 6, "const int&");

// A const-qualified parameter still binds a plain argument, and the argument
// still binds a const reference: qualification is an exact match, not a
// conversion, and the arithmetic underneath is unaffected.
int length(const char* s) {
  int n = 0;
  while (s[n]) n++;
  return n;
}

struct Vec {
  int x, y;
  Vec(int a, int b) { x = a; y = b; }
  int sum() const { return x + y; }
};

int total(const Vec& a, const Vec& b) { return a.sum() + b.sum(); }

int main() {
  char* p = 0;
  const char* q = "hello";
  int x = 7;
  const int& r = x;
  Vec a(1, 2);
  Vec b(3, 4);
  printf("%d %d %d %d %d %d\n", Kind<char*>::value, Kind<const char*>::value,
         Kind<int*>::value, Kind<const int*>::value, Kind<int&>::value,
         Kind<const int&>::value);
  printf("%d %d %d\n", length(q), total(a, b), (int)(p == 0) + r);
  return Kind<const char*>::value;
}
