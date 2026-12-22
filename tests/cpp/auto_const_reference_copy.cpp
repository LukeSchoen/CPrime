// Deduced `auto` is a new object: the top-level const of a const-reference
// initializer belongs to the source, not to the copy.  Qualifiers written on
// `auto` itself still qualify that new object.
#include <type_traits>

extern "C" int printf(const char*, ...);

struct Value {
  int number;
  Value(int n = 0) : number(n) {}
  Value& operator=(const Value& other) {
    number = other.number;
    return *this;
  }
};

int main() {
  Value source(3);
  const Value& sourceRef = source;
  auto copy = sourceRef;
  Value next(7);
  copy = next;

  const auto constant = sourceRef;
  static_assert(!std::is_const<decltype(copy)>::value,
                "a by-value auto copy is mutable");
  static_assert(std::is_const<decltype(constant)>::value,
                "const auto keeps its explicit const");
  printf("%d %d\n", copy.number, constant.number);
  return copy.number;
}
