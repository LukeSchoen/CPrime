// The shipped header set: written from scratch, found next to the compiler, and
// compiled with the compiler itself rather than against a system library.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <climits>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>
#include <memory>
#include <array>
#include <limits>
#include <typeinfo>
#include <exception>
#include <tuple>
#include <string_view>
#include <atomic>

namespace demo {
  struct Point {
    std::int32_t x, y;
    Point() { x = 0; y = 0; }
    Point(std::int32_t a, std::int32_t b) { x = a; y = b; }
    std::int32_t sum() const { return x + y; }
  };
}

int main() {
  std::size_t n = 5;
  std::uint32_t u = 7;
  std::int64_t big = 1000000;
  demo::Point p(3, 4);
  printf("%d %d %d %d\n", (int)n, (int)u, (int)(big / 1000000), p.sum());
  printf("%d %d %d\n", (int)sizeof(std::size_t), (int)sizeof(std::int32_t),
         (int)sizeof(std::int64_t));

  // One use of each of the newer headers, so including them is not the whole
  // proof: a trait, a pair, a smart pointer, an array, a limit and a type_info.
  printf("%d %d %d\n", (int)std::is_same<int, int>::value,
         (int)std::is_same<int, long>::value, (int)std::is_const<const int>::value);
  std::pair<int, int> pr = std::make_pair(1, 2);
  std::unique_ptr<demo::Point> up = std::make_unique<demo::Point>(6, 7);
  std::array<int, 3> ar = {1, 2, 3};
  printf("%d %d %d %d\n", pr.first + pr.second, up->sum(), ar[2],
         (int)std::numeric_limits<int>::max());
  printf("%d %d %d\n", (int)(typeid(int) == typeid(int)),
         (int)(typeid(int) == typeid(long)),
         (int)(std::strlen("abcd") + (unsigned)std::toupper('a')));
  return p.sum();
}
