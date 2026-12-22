// Constructor member initializer lists and scoped enums - two constructs every
// real C++ program uses.  `Ctor(args) : member(v), base(v) { ... }` runs the
// base and member constructors after the parameters are in place and before the
// class's own vtable is installed; a scalar member is assigned, a class member
// has its constructor called on the sub-object.
extern "C" int printf(const char*, ...);

int g_constructed = 0;

struct Base {
  int tag;
  Base() : tag(0) {}
  Base(int t) : tag(t) {}
};

struct Inner {
  int v;
  Inner() : v(-1) {}
  Inner(int x) : v(x * 10) {}
};

struct Outer : Base {
  int a;
  int b;
  Inner inner;
  const char* label;

  Outer() : Base(1), a(0), b(0), inner(), label("default") { g_constructed++; }
  Outer(int x, int y) : Base(2), a(x), b(y), inner(x + y), label("pair") {
    g_constructed++;
  }
};

enum class Colour { Red, Green, Blue };

const char* name_of(Colour c) {
  switch (c) {
    case Colour::Red: return "red";
    case Colour::Green: return "green";
    case Colour::Blue: return "blue";
  }
  return "?";
}

enum class Code : unsigned char { Ok = 0, Bad = 7 };

int main() {
  Outer d;
  Outer p(3, 4);
  printf("%d %d %d %d %s\n", d.tag, d.a, d.b, d.inner.v, d.label);
  printf("%d %d %d %d %s\n", p.tag, p.a, p.b, p.inner.v, p.label);
  printf("%d\n", g_constructed);

  Colour c = Colour::Green;
  printf("%s %s %s\n", name_of(c), name_of(Colour::Red), name_of(Colour::Blue));
  printf("%d %d\n", (int)Code::Ok, (int)Code::Bad);
  return 0;
}
