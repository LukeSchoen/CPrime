#include <cstddef>

template <std::size_t N>
struct Extent {
  typedef int type[N];
};

template <class N>
using Direct = typename Extent<std::size_t{N::value}>::type;

template <class N>
using Parenthesized = typename Extent<(std::size_t{N::value})>::type;

struct Three { static constexpr std::size_t value = 3; };
struct Two { static constexpr std::size_t value = 2; };

int main() {
  Direct<Three> direct;
  Parenthesized<Two> parenthesized;
  return sizeof(direct) != 3 * sizeof(int)
      || sizeof(parenthesized) != 2 * sizeof(int);
}
