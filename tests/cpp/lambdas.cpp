// Lambdas: a closure is a class whose captures are members and whose body is
// its `operator()`.  Value, reference and default captures, a captureless
// lambda, a body with a loop, and a lambda written inside a function template.
extern "C" int printf(const char*, ...);

template <class T>
T applyScale(T v, int k) {
  auto f = [k](int x) { return x * k; };
  return f((int)v);
}

int main() {
  int k = 2;
  int a = 10;
  auto byValue = [k](int v) { return v * k; };
  auto byRef = [&a](int v) { a = a + v; return a; };
  auto allByValue = [=](int v) { return v + k; };
  auto id = [](int v) { return v; };
  auto sum = [](int v) {
    int s = 0;
    for (int i = 1; i <= v; i++) s += i;
    return s;
  };
  int base = 100;
  auto addBase = [&](int v) { return v + base; };

  printf("%d %d %d %d\n", byValue(3), byRef(4), allByValue(5), a);
  printf("%d %d %d %d\n", id(9), sum(5), addBase(7), applyScale(3, 4));
  return byValue(3);
}
