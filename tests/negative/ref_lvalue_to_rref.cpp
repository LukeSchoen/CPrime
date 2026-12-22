// A `T&&` parameter does not bind a named lvalue: `x` is an lvalue whatever its
// declared type, so `g(x)` against `int g(int&&)` is ill-formed.
int g(int&& a) { return a; }

int main() {
  int x = 5;
  return g(x);
}
