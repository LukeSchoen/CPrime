// A class-template name written with no argument list is a *deduced*
// placeholder, so it is only meaningful where an initializer exists to deduce
// from.  Without one the declaration has no type at all, and the fence has to
// be a located diagnostic rather than a placeholder of size zero (G3.3).
#include <vector>

int main() {
  std::vector values;
  return (int)values.size();
}
