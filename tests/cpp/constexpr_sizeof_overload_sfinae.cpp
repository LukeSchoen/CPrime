template <bool, class T>
struct Enable {
  typedef T type;
};

template <class T>
struct Enable<false, T> {};

typedef char Yes;
struct No {
  char bytes[2];
};

template <class T>
T produce();

template <class T>
typename Enable<(sizeof(produce<T>().read(), 1) > 0), Yes>::type
detect(T const&);

No detect(...);

struct Reader {
  int read();
};

struct Writer {
  int read(int);
};

static_assert(sizeof(detect(produce<Reader>())) == sizeof(Yes),
              "the instantiated sizeof operand is valid");
static_assert(sizeof(detect(produce<Writer>())) == sizeof(No),
              "a failed member call removes the candidate");

template <class F, class A, class B>
typename Enable<sizeof(produce<F>()(produce<A>(), produce<B>()), 1), Yes>::type
callable(int);

template <class, class, class>
No callable(...);

static_assert(sizeof(callable<int (*)(int, int), int, int>(0)) == sizeof(Yes),
              "matching function-pointer arguments");
static_assert(sizeof(callable<int (*)(int, int), int*, int>(0)) == sizeof(No),
              "pointer-to-int is not a viable indirect call conversion");

int main() {
  return 0;
}
