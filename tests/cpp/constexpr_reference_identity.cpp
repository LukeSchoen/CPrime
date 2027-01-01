#include <cstdio>

struct Value {
  int number;
};

constexpr Value global = {9};

constexpr const int &reference(const Value &object) {
  const int &first = object.number;
  const int &second = first;
  return second;
}

static_assert(reference(global) == 9);
static_assert(&reference(global) == &global.number);

int main() {
  std::printf("%d %d\n", reference(global),
              &reference(global) == &global.number);
  return reference(global) != 9 || &reference(global) != &global.number;
}
