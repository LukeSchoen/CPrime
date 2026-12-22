// Variable templates - `template <class T, class U> constexpr bool is_same_v =
// is_same<T, U>::value;` - the `_v` spelling of every standard trait.  The name
// is known to be a template, so the `<` opens its argument list; the parameters
// are bound and the captured initializer is folded to a constant.
//
// The initializer is evaluated in the scope the template was *declared* in, so
// the shipped `_v` variables below fold `is_same<T,U>::value` where `is_same`
// lives, inside `namespace std`.
#include <type_traits>
#include <cstdio>

// A variable template with a value parameter, and one whose value is computed
// from another.
template <int N>
constexpr int square = N * N;

template <int N>
constexpr int square_plus_one = square<N> + 1;

static_assert(std::is_same_v<int, int>, "int is int");
static_assert(!std::is_same_v<int, char>, "int is not char");
static_assert(std::is_integral_v<unsigned long>, "an integer type");
static_assert(std::is_arithmetic_v<double>, "arithmetic");
static_assert(square<5> == 25, "five squared");
static_assert(square_plus_one<3> == 10, "nine plus one");

int main() {
  int same = (int)std::is_same_v<int, int>;
  int diff = (int)std::is_same_v<int, char>;
  int ptr = (int)std::is_pointer_v<int*>;
  int integral = (int)std::is_integral_v<double>;
  int arith = (int)std::is_arithmetic_v<float>;
  printf("%d %d %d %d %d\n", same, diff, ptr, integral, arith);
  printf("%d %d %d\n", square<4>, square<6>, square_plus_one<7>);
  return 0;
}
