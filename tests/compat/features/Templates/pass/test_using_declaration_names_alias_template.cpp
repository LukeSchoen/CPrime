// EXPECT_EXIT: 0
// A using-declaration that named an alias template was not recognized, so
// `using std::enable_if_t;` was read as an ordinary declaration and reported
// `type defaults to int` and then `';' expected (got 'std')`.  json.hpp takes
// exactly that spelling for the four C++14 utilities it uses
// (json.hpp:3073-3076).  Importing a class template already worked and stays
// a control.
#include <type_traits>
#include <utility>
#include <cstddef>

namespace imported
{
  using std::enable_if_t;
  using std::index_sequence;
  using std::index_sequence_for;
  using std::enable_if;
}

template<class T>
typename imported::enable_if_t<sizeof(T) == 4, int> only_int(T value)
{
  return (int)value;
}

template<class... T>
struct arity
{
  static const std::size_t value = imported::index_sequence_for<T...>::size();
};

int main()
{
  if (only_int(1) != 1) return 1;
  if (arity<int, char, long>::value != 3) return 2;
  imported::index_sequence<1, 2> sequence;
  (void)sequence;
  imported::enable_if<true, int>::type value = 4;
  return value == 4 ? 0 : 3;
}
