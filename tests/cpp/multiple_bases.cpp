// Multiple base subobjects.  A class with more than one base is laid out the way
// this ABI does it: the *primary* base - the first polymorphic one - is the
// object's first subobject, the rest follow in declaration order, and a class
// whose bases are all non-polymorphic keeps its declaration order.  Every member
// access carries its subobject's offset, a pointer or reference to any base
// names that subobject, the constructors run in declaration order and the
// destructors in reverse.
//
// Two defects the layout had are pinned here as well: a polymorphic class with a
// *non*-polymorphic base put its vtable pointer over the base's first member, and
// `D(int) : Base(x)` resolved to the constructor's own member entry instead of
// calling the base's constructor (the argument was stored into the first
// member, which reads the same only when the base's constructor assigns its
// parameter unchanged).
extern "C" int printf(const char*, ...);

int g_live = 0;

struct Pad {
  int pad;
  Pad() : pad(1) {}
};

struct Counted {
  int tag;
  Counted() : tag(0) { g_live++; }
  Counted(int t) : tag(t) { g_live++; }
  Counted(const Counted& other) : tag(other.tag) { g_live++; }
  ~Counted() { g_live--; }
};

struct Other {
  int other;
  Other() : other(0) {}
  Other(int o) : other(o) {}
};

// Plain multiple inheritance: bases in declaration order, then the members.
struct Both : Pad, Counted, Other {
  int own;
  Both() : Counted(4), Other(5) { own = 6; }
  Both(int t) : Counted(t), Other(t + 1) { own = t + 2; }
};

// A polymorphic base declared second is still the object's first subobject.
struct Poly {
  int p;
  Poly() : p(7) {}
  virtual int get() { return p; }
};

struct Mixed : Counted, Poly {
  int own;
  Mixed(int t) : Counted(t), Poly() { own = t + 3; }
};

// A non-polymorphic base and a class that introduces its own virtual functions:
// the object's vptr comes first and the base subobject follows it.
struct VptrFirst : Counted {
  int own;
  VptrFirst() : Counted(11), own(12) {}
  virtual int value() { return own; }
};

// Two polymorphic bases: the second one's subobject carries a table of its own,
// with this class's override in the slot the base's function had - so a call
// through either base reaches the override, and one through the derived type
// reaches it through the subobject the member belongs to.
struct PolyA {
  int a;
  PolyA() : a(1) {}
  virtual int first() { return a; }
  virtual ~PolyA() { g_live++; }
};

struct PolyB {
  int b;
  PolyB() : b(2) {}
  virtual int second() { return b; }
  virtual ~PolyB() { g_live++; }
};

struct TwoPolys : PolyA, PolyB {
  int own;
  TwoPolys() : own(3) {}
  int second() { return 200 + own; }
  ~TwoPolys() { g_live++; }
};

// A base with a user constructor and a class with none of its own: `new` still
// has to run the base's constructor (and install the vptr of a polymorphic one).
struct NeedsCtor {
  int tag;
  NeedsCtor() : tag(41) {}
};

struct ImplicitCtor : NeedsCtor {
  int own;
  virtual int value() { return own; }
};

static int tag_of(Counted& c) { return c.tag; }
static int other_of(Other* o) { return o->other; }
static int poly_of(Poly& p) { return p.get(); }

int main() {
  printf("sizes %d %d %d %d\n", (int)sizeof(Pad), (int)sizeof(Counted),
         (int)sizeof(Other), (int)sizeof(Both));

  Both b(2);
  printf("fields %d %d %d %d\n", b.pad, b.tag, b.other, b.own);
  printf("offsets %d %d %d\n", (int)((char*)&b.tag - (char*)&b),
         (int)((char*)&b.other - (char*)&b), (int)((char*)&b.own - (char*)&b));

  Counted* c = &b;
  Other* o = &b;
  printf("convert %d %d %d %d\n", c == (Counted*)&b, o == (Other*)&b,
         tag_of(b), other_of(&b));
  c->tag = 20;
  o->other = 21;
  printf("through bases %d %d %d\n", b.tag, b.other, b.own);

  Mixed m(9);
  printf("mixed %d %d %d %d\n", (int)sizeof(Mixed), m.tag, m.p, m.own);
  printf("mixed offsets %d %d %d\n", (int)((char*)&m.p - (char*)&m),
         (int)((char*)&m.tag - (char*)&m), (int)((char*)&m.own - (char*)&m));
  Poly* pm = &m;
  Counted* cm = &m;
  printf("mixed convert %d %d %d %d\n", pm == (Poly*)&m, cm == (Counted*)&m,
         poly_of(m), tag_of(*cm));

  VptrFirst v;
  printf("vptr first %d %d %d\n", (int)sizeof(VptrFirst), v.tag, v.value());

  TwoPolys t;
  PolyA* pa = &t;
  PolyB* pb = &t;
  printf("two polys %d %d %d %d\n", (int)sizeof(TwoPolys),
         (int)((char*)pb - (char*)&t), pa->first(), pb->second());
  printf("own call %d %d\n", t.first(), t.second());

  ImplicitCtor* heap = new ImplicitCtor;
  heap->own = 9;
  printf("heap %d %d\n", heap->tag, heap->value());
  delete heap;

  PolyA* doomed = new TwoPolys;
  delete doomed;

  printf("live %d\n", g_live);
  return 0;
}
