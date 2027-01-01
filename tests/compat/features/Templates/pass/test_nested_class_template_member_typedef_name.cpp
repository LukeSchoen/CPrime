/* A nested class template's body declares the members of its own scope, so a
   typedef it writes keeps the name it writes.  Flattening an enclosing class
   template's body rewrote every unqualified identifier to the namespace
   member it resolved to, which files
   `typedef is_convertible_impl<From, To> type;` inside
   `is_convertible_impl_select::rebind` under the namespace member
   `boost::type` (boost/type.hpp) whenever such a member exists; the later
   `Binder::type` lookup then reported
   `nested template type member '...::type' must be a typedef`.  That is what
   the consumer probe hit at boost/type_traits/is_convertible.hpp:427 through
   boost/date_time/gregorian/parsers.hpp on boost::tokenizer's
   `boost::is_convertible<Cat, Traversal>`. */
// EXPECT_EXIT: 0

namespace n
{
  /* The collision, as boost/type.hpp's `boost::type` collides with the
     nested body's member. */
  struct type
  {
    int unused;
  };

  template <bool B1, bool B2, bool B3>
  struct select
  {
    template <class From, class To>
    struct rebind
    {
      typedef From type;
    };
  };

  struct dispatch_base
  {
    typedef select<false, false, false> selector;
    typedef typename selector::template rebind<int, long> binder;
    typedef typename binder::type type;
  };
}

int main()
{
  n::dispatch_base::type value = 6;
  return value == 6 ? 0 : 1;
}
