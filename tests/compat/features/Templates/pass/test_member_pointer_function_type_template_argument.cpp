/* A class template instantiated with a function type whose parameter is a
   member pointer.  Completing the instantiation needs the Microsoft names of
   its member functions, and the synthesized tag a member pointer is stored
   under took whatever class body first spelled it out as its lexical owner:
   the mangle of the instantiation then walked that owner back into the
   argument list that holds the type itself and stopped at `native linkage
   type nesting too deep`.  A member pointer's flat tag name already carries
   its owner and its member type, so the mangle writes that name instead of
   walking the class body it happens to be declared in.

   A pointer-to-member declarator is also a type, not a functional cast, when
   it is the class template argument itself: reading the `C::*` of
   `box<bool (C::*)(int &, float)>` as a qualified member name reported
   `static data member name`.  The bool functional-cast lookahead now accepts
   the pointer-to-member operator, as the `void`-returning spelling of the
   same type already did. */
// EXPECT_EXIT: 0
#include <functional>

struct methods
{
  int m;
  bool cb(int &, float);
};

struct data_holder
{
  std::function<bool(int methods::*, float)> f;
};

struct method_holder
{
  std::function<void(bool (methods::*)(int &, float))> f;
};

template <class T> struct box { T *p; };
box<bool (methods::*)(int &, float)> free_box;

int main()
{
  data_holder data;
  data.f = [](int methods::*, float) { return true; };
  if (!data.f(0, 1.0f))
    return 1;

  method_holder method;
  method.f = [](bool (methods::*)(int &, float)) {};
  method.f(0);

  free_box.p = 0;
  return free_box.p == 0 ? 0 : 2;
}
