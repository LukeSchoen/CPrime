#include <exception>
#include <stdlib.h>

static int destroyed;
static int all_throw;
static void on_terminate() { _Exit(destroyed == 2 ? 0 : 5); }

struct Element {
  ~Element() noexcept(false) {
    ++destroyed;
    if (all_throw || destroyed == 1) throw 3;
  }
};

/* A `delete[]` invokes each element's destructor.  When one of them throws,
   the first exception propagates while the array cleanup still destroys the
   elements whose destructors have not run, and the storage is released.  A
   throw from a destructor invoked by that same cleanup happens during stack
   unwinding, so it must reach std::terminate rather than a raw fault.  The
   `int main(int, char **)` signature keeps this diverging case out of a
   combined unit, whose driver could never reach the members after the one
   that installs a terminate handler. */
int main(int argc, char **argv) {
  (void)argc; (void)argv;

  /* One element's destructor throws: the exception leaves the
     delete-expression, the remaining elements are destroyed, and the
     storage is released. */
  try { Element *array = new Element[3]; delete[] array; return 1; }
  catch (int value) { if (value != 3 || destroyed != 3) return 2; }

  /* Every element's destructor throws: the second throw happens while the
     array cleanup destroys the rest, so std::terminate runs the handler,
     which sees both destructor runs. */
  destroyed = 0;
  all_throw = 1;
  std::set_terminate(on_terminate);
  try { Element *array = new Element[3]; delete[] array; }
  catch (int) { return 3; }
  return 4;
}
