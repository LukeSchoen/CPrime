/* A full specialization is always selected over a partial specialization
   ([temp.class.spec] selection), but the partial patterns match by value
   while the full specialization's instance entry is recorded under the
   spelling of its argument list.  An argument list that reaches the full
   specialization spelled differently - the first argument computed from a
   dependent constant, as in boost::mpl::aux::or_impl's base clause, or a
   type argument written through a typedef - therefore used to pick the
   matching partial specialization instead.  boost::date_time ran into it
   through `or_impl<T1::type::value, ...>`, whose base clause could never
   reach the `or_impl<false, false_, false_, false_, false_>` terminal
   specialization, leaving the base class incomplete. */
// EXPECT_EXIT: 0

struct false_
{
  typedef false_ type;
  static const bool value = false;
};

struct true_
{
  typedef true_ type;
  static const bool value = true;
};

/* The boost::mpl::aux::or_impl family: the partial specialization's base
   clause computes the next first argument, and the full specialization
   terminates the chain. */
namespace aux
{
  template <bool C_, class T1, class T2, class T3, class T4>
  struct or_impl : true_
  {
  };

  template <class T1, class T2, class T3, class T4>
  struct or_impl<false, T1, T2, T3, T4>
    : or_impl<T1::type::value, T2, T3, T4, false_>
  {
  };

  template <>
  struct or_impl<false, false_, false_, false_, false_> : false_
  {
  };
}

template <class T1, class T2 = false_, class T3 = false_, class T4 = false_,
          class T5 = false_>
struct or_ : aux::or_impl<T1::type::value, T2, T3, T4, T5>
{
};

/* The same selection with the full specialization reached through a
   computed non-type argument and through a typedef of the type argument. */
template <bool C_, class T>
struct flag : true_
{
};

template <class T>
struct flag<false, T> : true_
{
};

template <>
struct flag<false, false_> : false_
{
};

typedef false_ false_alias;

template <class T>
struct via_value : flag<T::value, false_>
{
};

template <class T>
struct via_alias : flag<false, T>
{
};

int main()
{
  /* The full specialization must win even though the partial specialization
     also matches each argument list. */
  if (or_<false_>::value) return 1;
  if (via_value<false_>::value) return 2;
  if (via_alias<false_alias>::value) return 3;
  if (or_<false_, false_, false_, false_>::value) return 4;

  /* A partial specialization no full specialization matches still applies. */
  if (!or_<true_>::value) return 5;
  if (!via_alias<true_>::value) return 6;
  return 0;
}
