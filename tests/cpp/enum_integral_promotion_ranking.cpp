// An unscoped enum whose values fit in int promotes to int.  Reaching long,
// unsigned or floating parameters is a further standard conversion, so those
// overloads must not tie with the int overload.
#include <cstdio>

enum Slot {
  slot_head = 1,
  slot_ammo = 10
};

static int choose(int) { return 1; }
static int choose(unsigned int) { return 2; }
static int choose(long) { return 3; }
static int choose(long long) { return 4; }
static int choose(double) { return 5; }

int main() {
  Slot slot = slot_ammo;
  int chosen = choose(slot);
  printf("%d\n", chosen);
  return chosen == 1 ? 0 : 1;
}
