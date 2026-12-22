// A direct call resolved through ADL must not leave a relocation to the losing
// ordinary-lookup overload.
#include <cstdio>

struct Dead;
int consume(Dead *p);

namespace N {
struct Real {
  int value;
};
template <class T> int consume(T *p) {
  return p->value;
}
}

int main() {
  N::Real value{7};
  const int result = consume(&value);
  std::printf("%d\n", result);
  return result == 7 ? 0 : 1;
}
