// A `T&` parameter does not bind an rvalue ([dcl.init.ref]): `g` takes a
// non-const `int&`, and `static_cast<int&&>(x)` is an xvalue.  A located
// diagnostic, as CPrime rejects it.
int g(int& a) { return a; }

int main() {
  int x = 5;
  return g(static_cast<int&&>(x));
}
