// Braced-init-lists outside a declaration: as a call argument, as a returned
// value, and as the right side of an assignment.  Each is a copy-list-init of
// the target, which C++17 spells with braces wherever the target type is known,
// and `{7}` / `{}` are the scalar and value-initialized forms.
extern "C" int printf(const char*, ...);

struct Vec2 { int x, y; Vec2(int a, int b) : x(a), y(b) {} };
struct Agg { int a; int b; };

int sum(Vec2 v) { return v.x + v.y; }
int sum3(int k, Agg a, int m) { return k + a.a + a.b + m; }
Vec2 make_vec() { return { 4, 5 }; }
Agg make_agg() { return { 6, 7 }; }
int nine() { return { 9 }; }
int* nullp() { return {}; }

int main() {
  printf("%d\n", sum({ 1, 2 }));
  printf("%d\n", sum3(1, { 2, 3 }, 4));
  Vec2 v = make_vec();
  Agg a = make_agg();
  printf("%d %d\n", v.x, v.y);
  printf("%d %d\n", a.a, a.b);
  v = { 8, 9 };
  printf("%d %d\n", v.x, v.y);
  int x = { 10 };
  int y{ 11 };
  printf("%d %d %d %d\n", nine(), x, y, nullp() == 0 ? 1 : 0);
  return 0;
}
