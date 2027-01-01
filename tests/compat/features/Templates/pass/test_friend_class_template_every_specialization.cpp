/* A friend declaration that names a class template
   (`template<class T, bool B> friend class detail::base;`) befriends every
   specialization of that template, and the access check runs against the
   specialization's own token, which is not the template's name token.  The
   friendship was not found, so `core::value` reported `member function
   'value' is inaccessible`; the member-template call is what exposes it,
   while an ordinary private member call on the same path is not checked.
   `iterator_core_access::increment` called from `detail::iterator_facade_base`
   (a class template with partial specializations) is the shape this comes
   from.  A friend that names a specialization instead of the template still
   befriends only that specialization. */
// EXPECT_EXIT: 0

namespace detail
{
  template<class T, bool B> class base;
}

struct core
{
  template<class T, bool B> friend class detail::base;

private:
  template<class T> static int value(T v) { return (int)v; }
};

namespace detail
{
  template<class T, bool B> class base
  {
  public:
    int primary() { return core::value(1); }
  };

  template<class T> class base<T, false>
  {
  public:
    int specialized() { return core::value(2); }
  };
}

int main()
{
  if (detail::base<char, true>().primary() != 1) return 1;
  if (detail::base<char, false>().specialized() != 2) return 2;
  return 0;
}
