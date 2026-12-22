// Parameters, recursion, function pointers, and the calling convention.
int add(int a, int b) { return a + b; }
int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
long long big(long long a, long long b, long long c, long long d, long long e) {
  return a + b + c + d + e;
}
int apply(int (*f)(int, int), int a, int b) { return f(a, b); }
int (*pick(int which))(int, int) { return add; }

int main() {
  int total = 0;
  total += add(2, 3);
  total += fib(12);
  total += (int)big(1, 2, 3, 4, 5);
  total += apply(add, 20, 22);
  total += pick(1)(30, 12);
  return total % 251;
}
