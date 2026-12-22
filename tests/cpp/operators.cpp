// Operator overloading: members, free functions, the unary, subscript, call
// and stream forms, all decided by the same ranking table as an ordinary call.
extern "C" int printf(const char*, ...);

struct Vec {
  int a[4];
  Vec() { a[0]=0; a[1]=0; a[2]=0; a[3]=0; }
  Vec(int x, int y) { a[0]=x; a[1]=y; a[2]=0; a[3]=0; }
  int& operator[](int i) { return a[i]; }
  int operator[](int i) const { return a[i]; }
  Vec operator+(const Vec& o) const {
    Vec r; r[0]=a[0]+o.a[0]; r[1]=a[1]+o.a[1]; return r;
  }
  bool operator==(const Vec& o) const { return a[0]==o.a[0] && a[1]==o.a[1]; }
  Vec operator-() const { Vec r; r[0]=-a[0]; r[1]=-a[1]; return r; }
};

Vec operator*(const Vec& x, int k) {
  Vec r; r[0]=x[0]*k; r[1]=x[1]*k; return r;
}

struct Sink {
  int n;
  Sink() { n = 0; }
  Sink& operator<<(int v) { n = n * 10 + v; return *this; }
};

struct Scale {
  int k;
  Scale(int a) { k = a; }
  int operator()(int v) const { return v * k; }
};

// A user-defined increment: both forms read and write a member through `this`,
// and the postfix form's return value is the operator's, not the object's.
struct Count {
  int n;
  Count(int v) { n = v; }
  Count& operator++() { n = n + 1; return *this; }
  int operator++(int) { int old = n; n = n + 1; return old; }
  int get() const { return n; }
};

// A free-function increment: the object is the first argument.
struct FreeCount { int n; };
int operator++(FreeCount& c, int) { int old = c.n; c.n = c.n + 1; return old; }

int main() {
  Vec a(1,2), b(10,20);
  Vec c = a + b;
  Vec d = -c;
  Vec e = a * 5;
  Sink s;
  s << 1 << 2 << 3;
  Scale f(3);
  printf("%d %d %d %d %d %d %d %d\n",
         c[0], c[1], d[0], d[1], e[0], e[1], s.n, f(4));
  printf("%d %d\n", a == b, a == a);
  Count cnt(10);
  int post = cnt++;
  int pre = (++cnt).get();
  printf("count %d %d %d\n", post, pre, cnt.get());
  FreeCount fc;
  fc.n = 7;
  int fpost = fc++;
  printf("freecount %d %d\n", fpost, fc.n);
  return c[0] + e[1];
}
