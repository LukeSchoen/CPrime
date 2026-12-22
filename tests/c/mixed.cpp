extern "C" int printf(const char*, ...);

struct Shape {
  int kind;
  Shape(int k) { kind = k; }
  ~Shape() {}
  int describe() const { return kind * 100; }
};

struct Named {
  const char* name;
  int len;
  Named(const char* n, int l) { name = n; len = l; }
  int score() { return len * 3; }
  ~Named() {}
};

namespace app {
  int scale(int v, int k) { return v * k; }
  struct Pair { int a, b; int sum() const { return a + b; } };
}

int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

int main() {
  Shape s(4);
  Named n("hello", 5);
  app::Pair p;
  p.a = 6;
  p.b = 7;

  int total = s.describe() + n.score() + p.sum() + app::scale(3, 9) + fib(10);
  Shape* heap = new Shape(2);
  total += heap->describe();
  delete heap;

  int v[4] = {1, 2, 3, 4};
  for (int i = 0; i < 4; i++) total += v[i];

  double half = (double)total / 2.0;
  total += (int)half;
  printf("total=%d\n", total);
  return total % 251;
}
