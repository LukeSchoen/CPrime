// `constexpr` evaluation: a call whose arguments are constant is evaluated from
// the function's captured body rather than compiled, and a `const` or
// `constexpr` object carries its value so it can be used where a constant is
// required.  This is the mechanism the library subset leans on.
extern "C" int printf(const char*, ...);

const int LIMIT = 100;

constexpr int square(int x) { return x * x; }
constexpr int twice(int x) { return x + x; }
constexpr int quad(int x) { return square(twice(x)); }
constexpr int five() { return 5; }

struct Limits {
  static constexpr int maxv = 1000;
  static constexpr int minv = -1000;
};

int arr[square(3)];
int arr2[LIMIT > 50 ? 5 : 1];

static_assert(square(4) == 16, "square");
static_assert(quad(3) == 36, "a constexpr calling constexpr");
static_assert(five() == 5, "no arguments");
static_assert(LIMIT == 100, "a const global");
static_assert(Limits::maxv == 1000, "a static constexpr member");
static_assert(Limits::minv < 0, "a negative one");

int main() {
  printf("%d %d %d %d %d\n", square(5), twice(7), quad(2), LIMIT, Limits::maxv);
  printf("%d %d\n", (int)(sizeof(arr) / sizeof(arr[0])),
         (int)(sizeof(arr2) / sizeof(arr2[0])));
  return 0;
}
