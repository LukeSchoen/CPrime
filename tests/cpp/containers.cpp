// The shipped container/utility/limits headers: <array>, <utility> and
// <limits>.  `array<T, N>` holds `T elems[N]` (a data member whose type is a
// template parameter and whose extent is a value parameter), `pair` carries two
// template-typed members, `swap` is a function template that binds `T&`, and
// `numeric_limits` is a class template with explicit specializations.
//
// The `std::printf` call at the end is the qualified-statement form: a
// qualified *type* name starts a declaration, a qualified *function* name starts
// an expression.
#include <array>
#include <utility>
#include <limits>
#include <cstdio>

int main() {
  std::array<int, 4> a;
  for (int i = 0; i < 4; i++) a[i] = i * i;
  printf("%d %d %d\n", (int)a.size(), a.front(), a.back());

  std::array<int, 3> b;
  b.fill(7);
  printf("%d %d %d\n", b[0], b[1], b[2]);

  std::pair<int, char> p(3, 'x');
  printf("%d %d\n", p.first, (int)p.second);

  int x = 1, y = 2;
  std::swap(x, y);
  printf("%d %d\n", x, y);

  printf("%d %d\n", std::numeric_limits<int>::max(),
         std::numeric_limits<int>::min());
  printf("%d %d\n", (int)std::numeric_limits<int>::is_specialized,
         (int)std::numeric_limits<double>::is_specialized);

  std::printf("done\n");
  return 0;
}
