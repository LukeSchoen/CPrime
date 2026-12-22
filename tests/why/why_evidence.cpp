// The call shapes -why-expr prints a decision row for (G3.2).
int add(int a, int b) { return a + b; }
int add(double a, double b) { return (int)(a + b); }

struct S {
  int m(int) { return 1; }
  int m(double) { return 2; }
  int m(int, int) { return 3; }
};

int main() {
  S s;
  int i = add(1, 2);
  int j = s.m(1);
  int k = s.m(1.5);
  int l = s.m(1, 2);
  return i + j + k + l;
}
