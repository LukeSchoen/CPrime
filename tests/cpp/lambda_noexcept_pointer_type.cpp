#include <type_traits>

int main() {
  auto lambda = [](int value) noexcept { return value + 1; };
  using Pointer = int (*)(int) noexcept;
  static_assert(std::is_same<decltype(+lambda), Pointer>::value,
                "unary plus preserves noexcept in the function pointer type");
  Pointer pointer = lambda;
  return pointer(4) == 5 ? 0 : 1;
}
