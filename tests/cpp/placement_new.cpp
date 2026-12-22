// Placement new: `new (addr) T(...)` constructs at the caller's storage and
// allocates nothing - the address is the result.
extern "C" int printf(const char*, ...);

struct S { int a; S(int x) : a(x) {} };

int main() {
  char buf[sizeof(S)];
  S* p = new (buf) S(5);
  int i;
  int* q = new (&i) int(7);
  printf("%d %d\n", p->a, *q);
  return 0;
}
