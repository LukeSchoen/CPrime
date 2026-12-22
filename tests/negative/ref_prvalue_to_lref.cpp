// A `T&` parameter does not bind a prvalue: `x + 0` is a temporary, not a
// named object, so it cannot bind `int&`.
int g(int& a) { return a; }

int main() {
  int x = 5;
  return g(x + 0);
}
