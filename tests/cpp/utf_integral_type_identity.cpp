#include <type_traits>

static_assert(std::is_integral<char16_t>::value, "char16_t is integral");
static_assert(std::is_integral<char32_t>::value, "char32_t is integral");
static_assert(!std::is_same<char16_t, unsigned short>::value,
              "char16_t is a distinct type");
static_assert(!std::is_same<char32_t, unsigned int>::value,
              "char32_t is a distinct type");

int main() { return 0; }
