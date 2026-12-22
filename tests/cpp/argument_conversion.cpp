// Implicit argument conversion at a call site, and a functional-cast temporary
// in an expression - two things ordinary C++ writes constantly.
//
// `f(1)` against `void f(double)` must pass a *double* in an SSE register, not
// an int in a general one, so every argument is converted to its parameter type
// in its own frame temporary before the ABI registers are loaded (the
// conversion runs through RAX and XMM0, so interleaving it with the loads would
// let one argument's conversion clobber an earlier one).
extern "C" int printf(const char*, ...);

double scale(double a, double b) { return a * 10 + b; }
int trunc_to_int(double v) { return (int)v; }
long widen(int v) { return (long)v; }

struct Point {
  double x, y;
  Point(double a, double b) { x = a; y = b; }
  bool same(const Point& o) const { return x == o.x && y == o.y; }
  double gap(const Point& o) const { return x - o.x; }
};

int main() {
  // int literals into double parameters, on both sides.
  printf("%.1f\n", scale(1, 2));
  printf("%.1f\n", scale(1.5, 2.5));
  printf("%d %ld\n", trunc_to_int(3.9), widen(7));

  int i = 4;
  double d = 2.5;
  printf("%.1f %.1f\n", scale(i, d), scale(d, i));

  // A functional-cast temporary as a const reference argument.
  Point a(1, 2);
  printf("%d %d\n", (int)a.same(Point(1, 2)), (int)a.same(Point(3, 4)));
  printf("%.1f\n", a.gap(Point(4, 6)));
  return 0;
}
