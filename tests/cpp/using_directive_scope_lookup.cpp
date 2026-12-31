// Ordinary scopes without a using-directive must retain their exact lookup
// path, and nested using scopes must see only their own imported namespace.
extern "C" int printf(const char*, ...);

namespace ns {
int pick(int v) { return v + 10; }
int other(int v) { return v + 20; }
}

int main() {
  int a = 1, b = 2, c = 3;
  int total = 0;
  {
    using namespace ns;
    total = pick(a) + other(b);
  }
  {
    int local = 4;
    total += local;
  }
  {
    using namespace ns;
    total += pick(c);
  }
  printf("%d\n", total);
  return 0;
}
