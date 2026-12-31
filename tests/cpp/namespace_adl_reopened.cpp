// A reopened namespace's members must remain visible to qualified lookup,
// argument-dependent operator lookup, and default-argument replay.
extern "C" int printf(const char*, ...);

namespace one {
const int Base = 10;
struct Num { int v; };
Num operator+(Num a, int b) { Num r; r.v = a.v + b; return r; }
}
namespace one {
int read(const Num& a) { return a.v + 1; }
int offset(const Num& a, int x = Base) { return a.v + x; }
}
namespace two {
const int Base = 20;
struct Other {
  int v;
  int shifted(int x = Base) const { return v + x + 1; }
};
}

int main() {
  one::Num a; a.v = 4;
  two::Other b; b.v = 7;
  one::Num c = a + 3;
  printf("%d %d %d\n", c.v, one::read(c), b.shifted());
  return 0;
}
