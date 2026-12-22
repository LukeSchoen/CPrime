// Every `return` describes the objects live at that point, and the description
// must not be consumed by the first return in a function.  A by-value record
// parameter and a named local each own an object with a destructor, over three
// exit points (an early return, a second return, and a recursive call).
#include <cstdio>

int live = 0;
int copies = 0;

struct Obj {
  int id;
  Obj(int i) : id(i) { live++; }
  Obj(const Obj& o) : id(o.id) { copies++; live++; }
  ~Obj() { live--; }
  int get() const { return id; }
};

int probe(Obj o, int n) {
  if (n <= 0) return o.get();     // exit one: the parameter only
  Obj local(n);                   // a named local with a destructor
  if (n == 1) return local.get(); // exit two: the parameter and the local
  return probe(o, n - 1);         // exit three: through a recursive call
}

int main() {
  Obj a(7);
  int r1 = probe(a, 0);
  int r2 = probe(a, 2);
  int r3 = probe(a, 1);
  printf("%d %d %d\n", r1, r2, r3);
  printf("copies=%d live=%d\n", copies, live);
  return 0;
}
