#include <type_traits>

static_assert(std::is_same<std::common_type<int, double>::type, double>::value,
              "two-argument common type");
static_assert(std::is_same<std::common_type_t<int, double, float>, double>::value,
              "three-argument common type");

int main() { return 0; }
