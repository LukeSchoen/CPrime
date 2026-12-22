// Scalar and class reference *parameters* - the ABI case a real program hits
// constantly (`void f(int&)`, `void g(const T&)`, a generic `swap`).  The callee
// receives the referent's address; an lvalue argument passes its own address and
// an rvalue argument passes the address of its own temporary.
extern "C" int printf(const char*, ...);

void set_to_42(int& a) { a = 42; }
void bump(int& a) { a = a + 1; }
int read(int& a) { return a; }
int read_const(const int& a) { return a; }

template <class T>
void tswap(T& a, T& b) {
  T t = a;
  a = b;
  b = t;
}

struct Point {
  int x, y;
  Point() { x = 0; y = 0; }
  Point(int a, int b) { x = a; y = b; }
};

int sum(const Point& p) { return p.x + p.y; }

// A reference *parameter* passed on to another call.  The callee already holds
// the referent's address, so reading it as a value dereferences once and passing
// it to a by-reference parameter hands over that same address.
int add1(int v) { return v + 1; }
int relay(int& a) { return add1(a); }
int relay_const(const int& a) { return add1(a); }
void cascade(int& a, int& b) { bump(a); set_to_42(b); }

int main() {
  int x = 1;
  set_to_42(x);
  bump(x);
  printf("%d %d\n", x, read(x));

  int p = 3, q = 4;
  tswap(p, q);
  printf("%d %d\n", p, q);

  printf("%d %d\n", read_const(7), read_const(x));

  Point a(2, 5);
  Point b(10, 20);
  printf("%d %d\n", sum(a), sum(b));

  // A reference held in a local, written through twice.
  int& r = x;
  r = 5;
  r = r * 2;
  printf("%d\n", x);

  int rv = 9;
  printf("%d %d\n", relay(rv), relay_const(rv));
  int cv = 1, dw = 2;
  cascade(cv, dw);
  printf("%d %d\n", cv, dw);
  return 0;
}
