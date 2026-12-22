// A *condition with a declaration* ([stmt.select]): if (T x = e) and
// while (T x = e).  The variable's scope is the whole statement, so it is
// built, tested, and destroyed where that scope ends - and in a while it is
// destroyed and rebuilt on every pass.
extern "C" int printf(const char*, ...);

struct Guard {
  int v;
  Guard(int a) { v = a; printf("+%d ", v); }
  Guard(const Guard& o) { v = o.v; printf("c%d ", v); }
  ~Guard() { printf("-%d ", v); }
  operator bool() const { return v != 0; }
};

int step(int n) { return n - 1; }

int main() {
  int n = 3;
  int total = 0;
  while (int x = step(n)) { total += x; n = x; }
  printf("%d\n", total);
  if (int code = total - 3) { printf("then %d\n", code); } else { printf("else\n"); }
  if (Guard g = Guard(7)) { printf("guard %d\n", g.v); }
  return 0;
}
