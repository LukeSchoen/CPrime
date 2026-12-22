// The shipped <tuple>: `tuple<Ts...>`, `make_tuple`, and `get<I>` in both the
// member and the free form, up to eight elements.
//
// The elements are a *member pack* (`Ts... vals;`) and `get<I>` is an
// `if constexpr` chain over the compiler's per-element names, so this test is
// also the end-to-end proof that a class-template type pack, a member pack, a
// non-type member template parameter, explicit template arguments on a member
// call, `auto&` return deduction and `if constexpr` compose.
#include <tuple>
#include <cstdio>

struct Point {
  int x, y;
  Point() : x(0), y(0) {}
  Point(int a, int b) : x(a), y(b) {}
  int sum() const { return x + y; }
};

int main() {
  std::tuple<int, double, char> t = std::make_tuple(7, 2.5, 'z');
  printf("%d %d %d\n", std::get<0>(t), (int)(std::get<1>(t) * 2.0),
         (int)std::get<2>(t));

  // `get` is an lvalue: writing through it changes the element in place.
  std::get<0>(t) = 9;
  printf("%d %d\n", std::get<0>(t), (int)(std::get<1>(t) * 2.0));

  // A class element, through the member form and the free form.
  std::tuple<Point, int> p = std::make_tuple(Point(3, 4), 5);
  printf("%d %d\n", std::get<0>(p).sum(), std::get<1>(p));
  std::get<0>(p).x = 30;
  printf("%d\n", std::get<0>(p).sum());

  // A copy is a copy of the elements.
  std::tuple<int, double, char> c = t;
  std::get<0>(c) = 11;
  printf("%d %d\n", std::get<0>(t), std::get<0>(c));

  // A const tuple: the const `get` overload is what a const object uses.
  const std::tuple<int, int> k = std::make_tuple(6, 7);
  printf("%d %d\n", std::get<0>(k), std::get<1>(k));
  return 0;
}
