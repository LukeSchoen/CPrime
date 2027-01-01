#include <type_traits>

struct Referenced {
  int &value;
  Referenced() = default;
};

struct ConstantMember {
  const int value;
  ConstantMember() = default;
};

struct Empty {
  Empty() = default;
};

struct Initialized {
  int value = 3;
  Initialized() = default;
};

struct Outside {
  Outside();
};

Outside::Outside() = default;

struct Nested {
  Empty empty;
};

static_assert(!std::is_default_constructible<Referenced>::value);
static_assert(!std::is_trivially_constructible<Referenced>::value);
static_assert(!std::is_default_constructible<ConstantMember>::value);
static_assert(std::is_trivially_constructible<Empty>::value);
static_assert(!std::is_trivially_constructible<Initialized>::value);
static_assert(!std::is_trivially_constructible<Outside>::value);
static_assert(std::is_trivially_constructible<Nested>::value);

int main() {
  Empty empty;
  Nested nested;
  return sizeof(empty) + sizeof(nested) == 2 ? 0 : 1;
}
