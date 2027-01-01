/* A partial specialization whose pattern spells a namespace-qualified
   argument crashed the compiler.  `parse_btype`'s namespace-qualified-name
   branch allocated its replay buffer only after the `::` was seen, but the
   fall-through for a plain namespace spelling still released the buffer, so
   the release freed an uninitialized pointer; replaying the pattern of
   `selected<T, d::false_t>` therefore crashed as soon as the specialization
   was matched, which is what stopped every
   `boost::equality_comparable<...>` instantiation in boost/operators.hpp. */
// EXPECT_EXIT: 0

namespace d
{
  struct false_t
  {
  };
}

template <class T, class O>
struct selected;

template <class T>
struct selected<T, d::false_t>
{
  static const int value = 1;
};

int main()
{
  return selected<int, d::false_t>::value == 1 ? 0 : 1;
}
