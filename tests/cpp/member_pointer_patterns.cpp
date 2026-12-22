// A member-pointer *pattern* whose owner is a template parameter, and the
// deduction that matches one ([temp.deduct], [temp.class.spec]).  The owner of
// `T C::*` is read as a type parameter of the template being read, so
// `X<R C::*>` and `kind(R C::*p)` parse; deduction binds the owner and the
// member, and the member type of a pointer to member *function* is the whole
// function type - which is what tells the two kinds apart in <type_traits>.
#include <type_traits>

struct Obj {
  int value;
  int add(int amount) { value += amount; return value; }
  int read() const { return value; }
};

struct Derived : Obj { int extra; };

// (1) a partial specialization over a member pointer with a dependent owner
template <class T> struct Kind { static const int value = 0; };
template <class M, class C> struct Kind<M C::*> { static const int value = 1; };

// (2) a member *function* pointer is its own shape: the member type is a
// function type, and `is_function` reads it
template <class T> struct Fn { static const int value = 0; };
template <class M, class C> struct Fn<M C::*> {
  static const int value = std::is_function<M>::value ? 1 : 0;
};

// (3) a dependent owner in a *parameter*
template <class M, class C> int data_kind(M C::*p) { (void)p; return 1; }
template <class M, class C> int func_kind(M C::*p) {
  return std::is_function<M>::value ? 2 : 3;
}

int main() {
  if (Kind<int Obj::*>::value != 1) return 1;
  if (Kind<int (Obj::*)(int)>::value != 1) return 2;
  if (Fn<int Obj::*>::value != 0) return 3;
  if (Fn<int (Obj::*)(int)>::value != 1) return 4;
  if (Fn<int (Obj::*)() const>::value != 1) return 5;
  Obj obj;
  obj.value = 0;
  if (data_kind(&Obj::value) != 1) return 6;
  if (func_kind(&Obj::add) != 2) return 7;
  if (func_kind(&Obj::read) != 2) return 8;
  // A member pointer converts only to itself, and a member function is called
  // through an object of a class derived from the member's class.
  int (Obj::*pf)(int) = &Obj::add;
  Derived derived;
  derived.value = 1;
  if ((derived.*pf)(2) != 3) return 9;
  int Obj::*pd = &Obj::value;
  derived.*pd = 7;
  if (derived.value != 7) return 10;
  return 0;
}
