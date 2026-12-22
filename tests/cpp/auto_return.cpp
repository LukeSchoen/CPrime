// `auto` return type: deduced from the body by replaying it once and rolling the
// code back, so a returned double is a double and a returned record is a record.
extern "C" int printf(const char*, ...);

struct P { int x, y; };

auto add2(int a, int b) { return a + b; }
auto scale(double x) { return x * 2.5; }
auto mkp(int a, int b) { P p; p.x = a; p.y = b; return p; }
auto pick(int k) { if (k > 0) return k * 2; return k * 3; }
auto addr(P* p) { return p; }
auto declared(int);
auto declared(int v) { return v + 100; }

int main() {
  P p = mkp(3, 4);
  P* q = addr(&p);
  printf("%d %f %d %d\n", add2(3, 4), scale(2.0), pick(5), pick(-5));
  printf("%d %d %d %d\n", p.x, p.y, declared(1), q->y);
  return add2(1, 2);
}
