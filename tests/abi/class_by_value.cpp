// The same ABI with classes: a class parameter travels by the same rules as a C
// struct, a hidden pointer when it is larger than eight bytes, and a returned
// class comes back either in RAX or through the caller's buffer.  Constructors
// and destructors run at the right moments on both sides.
#include <cstdio>

int live = 0;

struct Small {
  int a;
  Small(int x) : a(x) { live++; }
  Small(const Small& o) : a(o.a) { live++; printf("copy small %d\n", a); }
  ~Small() { live--; }
  int get() const { return a; }
};

struct Big {
  int a, b, c;
  Big(int x, int y, int z) : a(x), b(y), c(z) { live++; }
  Big(const Big& o) : a(o.a), b(o.b), c(o.c) { live++; printf("copy big %d\n", a); }
  ~Big() { live--; }
  int sum() const { return a + b + c; }
};

struct Pod {
  double d;
  int i;
};

int takeSmall(Small s) { return s.get(); }
int takeBig(Big b) { return b.sum(); }
int takePod(Pod p) { return (int)(p.d * 2.0) + p.i; }

Small makeSmall(int x) { return Small(x); }
Big makeBig(int x) { return Big(x, x + 1, x + 2); }

int main() {
  Small s(5);
  printf("takeSmall %d\n", takeSmall(s));
  printf("live %d\n", live);

  Pod p;
  p.d = 1.5;
  p.i = 3;
  printf("takePod %d\n", takePod(p));

  Big b(1, 2, 3);
  printf("takeBig %d\n", takeBig(b));
  printf("made %d\n", makeBig(10).sum());
  printf("made small %d\n", makeSmall(11).get());
  // Two class arguments are copied in an *unspecified* order, so this case keeps
  // one class argument per call: the counter below is then a fixed sequence.
  printf("take %d\n", takeSmall(s));
  printf("take %d\n", takeBig(b));
  printf("live %d\n", live);
  return 0;
}
