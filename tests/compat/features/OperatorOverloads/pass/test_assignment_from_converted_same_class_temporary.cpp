// A class that declares an assignment operator which cannot bind a temporary
// (here `A &operator=(A &)`) and another one whose parameter needs a
// user-defined conversion has to select the converted operator for
// `a = A()`: the temporary cannot reach the copy assignment, and because the
// class declares one there is no implicit assignment to fall back to.
// std::auto_ptr's `operator=(auto_ptr_ref<T>)` is the standard-library
// instance of the shape.
struct Ref {
  int *p;
};

static int copy_assignment_calls = 0;
static int converted_assignment_calls = 0;

struct A {
  int *p;

  A() : p(0) {}
  A &operator=(A &other) { ++copy_assignment_calls; p = other.p; return *this; }
  A &operator=(Ref value) { ++converted_assignment_calls; p = value.p; return *this; }

  operator Ref() { Ref result; result.p = (int *)0x7; p = 0; return result; }
};

int main() {
  A a;
  a = A();
  if (converted_assignment_calls != 1) return 1;
  if (copy_assignment_calls != 0) return 2;
  return a.p == (int *)0x7 ? 0 : 3;
}
