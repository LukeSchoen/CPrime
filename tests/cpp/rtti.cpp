// RTTI: `typeid` yields the `std::type_info` object for a type, and for a
// *polymorphic glvalue* it yields the object's dynamic type - the vtable's slot
// zero is that class's type_info pointer, so a base pointer or reference answers
// with the most-derived class.
//
// The *spelling* of `name()` is this compiler's own (and CPrime's is different),
// so this test never prints it - only whether it is there at all.  Equality is
// identity, which is what the standard promises.
//
// `Widget` below has no constructor of its own: a polymorphic class with an
// implicit default constructor still needs one, because that is where the vptr
// is installed.
#include <typeinfo>
extern "C" int printf(const char*, ...);

struct Widget {
  int id;
  virtual int kind() { return 1; }
};

struct Button : Widget {
  virtual int kind() { return 2; }
};

struct Slider : Widget {
  virtual int kind() { return 3; }
};

int kind_of(Widget& w) { return w.kind(); }

int main() {
  // A polymorphic class with an implicit default constructor: dispatch through
  // the base must work at all.
  Widget w;
  Button b;
  Slider s;
  printf("%d %d %d\n", w.kind(), b.kind(), kind_of(s));

  // Static typeid: a type, an object, a pointer.
  printf("%d %d\n", (int)(typeid(int) == typeid(int)),
         (int)(typeid(int) == typeid(double)));
  printf("%d %d\n", (int)(typeid(Widget) == typeid(Button)),
         (int)(typeid(Widget) == typeid(Widget)));

  // Dynamic typeid through a base pointer and a base reference.
  Widget* pw = &b;
  Widget& rw = s;
  printf("%d %d\n", (int)(typeid(*pw) == typeid(Button)),
         (int)(typeid(*pw) == typeid(Widget)));
  printf("%d %d\n", (int)(typeid(rw) == typeid(Slider)),
         (int)(typeid(rw) == typeid(Button)));

  // The static type is used for a pointer, and for a non-polymorphic operand.
  printf("%d %d\n", (int)(typeid(pw) == typeid(Widget*)), (int)(typeid(pw) == typeid(Button*)));
  printf("%d %d\n", (int)(typeid(42) == typeid(int)), (int)(typeid(2.5) == typeid(double)));

  // Identity: the same typeid twice is the same object, and `name()` is there.
  printf("%d %d\n", (int)(&typeid(int) == &typeid(int)),
         (int)(typeid(int).name() != 0));
  return 0;
}
