// The `constexpr` evaluator, past a single `return`: local variables,
// assignment, `if`/`else`, `while`, `for`, `break`/`continue` and recursion,
// all with the same step budget that keeps a runaway evaluation a diagnostic.
extern "C" int printf(const char*, ...);

constexpr int factorial(int n) {
  int r = 1;
  for (int i = 2; i <= n; i++) r = r * i;
  return r;
}

constexpr int sum_to(int n) {
  int s = 0;
  int i = 1;
  while (i <= n) {
    s = s + i;
    i++;
  }
  return s;
}

constexpr int fib(int n) {
  if (n < 2) return n;
  return fib(n - 1) + fib(n - 2);
}

constexpr int count_even(int n) {
  int c = 0;
  for (int i = 0; i < n; i++) {
    if (i % 2 != 0) continue;
    if (i > 6) break;
    c = c + 1;
  }
  return c;
}

constexpr int clamp(int v, int lo, int hi) {
  if (v < lo) return lo;
  else if (v > hi) return hi;
  return v;
}

// A compile-time array bound, a compile-time array size and compile-time
// constant members all read the same evaluator.
int table[factorial(5)];
static_assert(factorial(5) == 120, "five factorial");
static_assert(sum_to(10) == 55, "the first ten integers");
static_assert(fib(10) == 55, "the tenth Fibonacci number");
static_assert(count_even(20) == 4, "zero, two, four, six");
static_assert(clamp(9, 1, 5) == 5, "clamped high");

struct Limits {
  static constexpr int lo = clamp(-3, 0, 10);
  static constexpr int hi = clamp(99, 0, 10);
};
static_assert(Limits::lo == 0 && Limits::hi == 10, "clamped members");

int main() {
  printf("%d %d %d\n", factorial(6), sum_to(4), fib(8));
  printf("%d %d %d\n", count_even(20), clamp(9, 1, 5), Limits::hi);
  printf("%d\n", (int)(sizeof(table) / sizeof(table[0])));
  return 0;
}
