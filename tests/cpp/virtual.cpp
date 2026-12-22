// Virtual functions: a vtable per polymorphic class, a vptr at offset zero,
// an override that replaces its base's slot, name hiding, and dispatch through
// a base pointer and a base reference.
extern "C" int printf(const char*, ...);

struct Shape {
  int kind;
  Shape() { kind = 0; }
  Shape(int k) { kind = k; }
  virtual int area() { return 1; }
  virtual int sides() { return 1; }
  int tag() { return kind * 10; }
};

struct Square : Shape {
  int side;
  Square(int s) { kind = 7; side = s; }
  int area() { return side * side; }
  int sides() { return 4; }
};

struct Unit : Shape {
  int v;
  Unit() { kind = 9; v = 3; }
};

int total(Shape& a, Shape& b) { return a.area() + b.area(); }

int main() {
  Shape sh(3);
  Square sq(5);
  Unit u;

  printf("%d %d %d %d\n", sh.area(), sh.sides(), sq.area(), sq.sides());
  printf("%d %d %d\n", sq.tag(), u.area(), u.sides());

  Shape* p = &sq;
  Shape& r = sq;
  printf("%d %d %d\n", p->area(), p->sides(), r.area());
  printf("%d\n", total(sq, u));
  return sq.area();
}
