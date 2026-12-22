// The C++ side of the C11 header: the global atomic typedefs and the compiler
// builtins remain usable from a C++ translation unit.  The flag helpers are
// covered by the C fence, where both compilers provide their C library face.
#include <stdatomic.h>

int main() {
  atomic_int alias_object = 0;
  int value = 4;
  int expected = 4;
  int desired = 9;
  int observed = 0;
  if (sizeof(alias_object) == 0) return 1;
  if (!__atomic_compare_exchange(&value, &expected, &desired, 0,
                                 __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 2;
  __atomic_load(&value, &observed, __ATOMIC_ACQUIRE);
  if (observed != 9) return 3;
  if (__atomic_fetch_add(&value, 3, __ATOMIC_RELAXED) != 9) return 4;
  __atomic_load(&value, &observed, __ATOMIC_SEQ_CST);
  if (observed != 12) return 5;
  return 0;
}
