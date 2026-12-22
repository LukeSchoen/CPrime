// Short-circuit evaluation and the conditional operator, with the side effect
// counted so the test can tell whether the right side ran.
extern "C" int printf(const char*, ...);

int g_calls = 0;
int bump() { g_calls++; return 1; }

int main() {
  int zero = 0;
  int one = 1;
  int a = zero && bump();      // right side must not run
  int b = one || bump();       // right side must not run
  int c = one && bump();       // right side runs
  int d = zero || bump();      // right side runs
  int e = one ? 7 : bump();    // only the chosen arm runs
  printf("%d %d %d %d %d\n", a, b, c, d, e);
  printf("%d\n", g_calls);
  return g_calls + e;
}
