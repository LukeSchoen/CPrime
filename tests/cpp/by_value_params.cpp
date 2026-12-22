// A by-value *class* parameter followed by more parameters.  The callee owns a
// copy of the record, and that copy must not disturb the registers the remaining
// parameters arrive in: one of the copy's scratch registers, r8, is also the
// third argument register, so a copy made while the parameter registers are still
// being read destroys the parameter that follows it.
//
// Every shape is here: a class followed by two scalars, two classes in a row, a
// class in the middle, a free function, and a class with a user-declared copy
// constructor (whose call is the most register-hungry form).
#include <cstdio>

// Each call makes a copy the callee owns, so every copy must be destroyed too:
// the live count at the end is the two named objects in `main`, and nothing else.
int copies = 0;
int live = 0;

struct Box {
  int v;
  Box(int x) : v(x) { live++; }
  Box(const Box& o) : v(o.v) {
    copies++;
    live++;
  }
  ~Box() { live--; }
};

struct Reader {
  int base;
  Reader() : base(100) {}

  int sum(Box b, int a, int c) const { return base + b.v + a + c; }
  int pair_sum(Box b, Box d) const { return b.v * 10 + d.v; }
  int middle(int a, Box b, int c) const { return a * 1000 + b.v * 10 + c; }
};

int free_fn(Box b, int k, Box d) { return b.v * 10 + k * 100 + d.v; }

int main() {
  Reader r;
  Box one(1);
  Box two(2);
  printf("%d %d %d\n", r.sum(one, 3, 4), r.pair_sum(one, two), r.middle(5, two, 6));
  printf("%d\n", free_fn(one, 7, two));
  printf("copies=%d live=%d\n", copies, live);
  return 0;
}
