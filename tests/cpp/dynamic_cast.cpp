// `dynamic_cast` - the other half of RTTI.  A cast to a pointer walks the
// object's *dynamic* class's base table (vtable slot 1) looking for the target,
// and answers null when it is not there.  With single inheritance and the base at
// offset zero, a successful match needs no pointer adjustment.
//
// `typeid` and the base table are both found through the object's vptr, so the
// vtable reserves its first two slots for them; that is why a failing
// `dynamic_cast` can be a null answer rather than a wrong pointer.
#include <typeinfo>
extern "C" int printf(const char*, ...);

struct Base {
  virtual int kind() { return 1; }
  virtual ~Base() {}
};
struct Mid : Base {
  virtual int kind() { return 2; }
};
struct Leaf : Mid {
  virtual int kind() { return 3; }
};
struct Other : Base {
  virtual int kind() { return 9; }
};

int main() {
  Leaf leaf;
  Other other;
  Base* pb = &leaf;
  Base* po = &other;
  Base* pn = 0;

  // Down, sideways and cross casts, all resolved at run time.
  printf("%d %d\n", (int)(dynamic_cast<Leaf*>(pb) != 0),
         (int)(dynamic_cast<Leaf*>(po) != 0));
  printf("%d %d\n", (int)(dynamic_cast<Mid*>(pb) != 0),
         (int)(dynamic_cast<Other*>(pb) != 0));
  printf("%d %d\n", (int)(dynamic_cast<Leaf*>(po) != 0),
         (int)(dynamic_cast<Other*>(po) != 0));

  // A successful cast is the same object: dispatch through it agrees.
  Leaf* pl = dynamic_cast<Leaf*>(pb);
  printf("%d %d\n", pl->kind(), (int)(dynamic_cast<Base*>(pl) != 0));

  // A null operand is a null answer, not a crash.
  printf("%d\n", (int)(dynamic_cast<Leaf*>(pn) != 0));

  // The static type still drives `typeid` on a pointer.
  printf("%d %d\n", (int)(typeid(pb) == typeid(Base*)),
         (int)(typeid(*pb) == typeid(Leaf)));

  // The *reference* form: a hit is the object, a miss throws `std::bad_cast`
  // rather than answering null.  `catch (const std::exception&)` catches it
  // through the base the thrown object carries.
  try {
    Leaf& lr = dynamic_cast<Leaf&>(*pb);
    printf("%d\n", lr.kind());
  } catch (const std::exception& e) {
    printf("miss %s\n", e.what());
  }
  try {
    Other& orf = dynamic_cast<Other&>(*pb);
    printf("%d\n", orf.kind());
  } catch (const std::bad_cast& e) {
    printf("miss %s\n", e.what());
  }
  return 0;
}
