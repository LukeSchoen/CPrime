/* A `::`-qualified class template spelling followed by a nested typedef of a
   nested typedef - `Q<A, B>::type::trait_t` - only followed one `::` member
   in parse_btype, while the unqualified spelling followed the whole chain.
   The parser therefore stopped after `type` and took `trait_t` for the
   declarator name, which reported `';' expected (got 'traits')`.  The
   qualified path now follows the nested-type chain too.  This is the shape
   boost/lexical_cast/detail/converter_lexical.hpp reaches with
   `boost::conditional<...>::type::trait_t traits`. */
// EXPECT_EXIT: 0

namespace d
{
  template <class A, class B>
  struct wrap
  {
    typedef A type;
  };

  struct X
  {
    typedef int trait_t;
  };

  struct Y
  {
  };

  template <class Source, class Target>
  struct traits
  {
    /* `d::wrap<...>` is qualified, and the member of its `type` follows. */
    typedef typename d::wrap<d::X, d::Y>::type::trait_t traits;
  };
}

int main()
{
  /* `wrap<...>::type` is `X`, whose `trait_t` is `int`. */
  return sizeof(d::traits<int, int>::traits) == sizeof(int) ? 0 : 1;
}
