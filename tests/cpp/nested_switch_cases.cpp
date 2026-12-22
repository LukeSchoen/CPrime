// A switch inside another switch's default arm must not overwrite the
// enclosing switch's case table when the inner dispatch is emitted.
#include <cstdio>

static int pick(int outer, int inner) {
  switch (outer) {
    case 1:
      return 10;
    case 2:
      return 20;
    default:
      switch (inner) {
        case 1:
          return 31;
        case 2:
          return 32;
        default:
          return 39;
      }
  }
}

int main() {
  std::printf("%d %d %d %d\n", pick(1, 2), pick(2, 1), pick(9, 1), pick(9, 2));
  return 0;
}
