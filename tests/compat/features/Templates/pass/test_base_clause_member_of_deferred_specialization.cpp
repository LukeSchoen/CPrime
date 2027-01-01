/* Boost.MPL's `eval_if<C,F1,F2>` derives from `if_<C,F1,F2>::type`, and the
   `if_` of the same header reads the condition's `value`.  When `eval_if` is
   replayed, its base clause resolves the member `type` of a specialization
   that the replay published with its identity alone, so the member lookup has
   to define that specialization first; otherwise the base clause reports
   `base class type expected` (the consumer stopped at
   boost/mpl/eval_if.hpp:40 through boost/date_time/gregorian/parsers.hpp). */

template <bool B, class T1, class T2> struct if_c_local
{
  typedef T1 type;
};

template <class T1, class T2> struct if_c_local<false, T1, T2>
{
  typedef T2 type;
};

template <class C, class F1, class F2> struct if_local
{
  typedef typename if_c_local<(bool)C::value, F1, F2>::type type;
};

template <class C, class F1, class F2>
struct eval_if_local : if_local<C, F1, F2>::type
{
};

template <class T> struct flag_false
{
  static const bool value = false;
};

template <class T> struct flag_true
{
  static const bool value = true;
};

struct chosen
{
  int a;
};

struct other
{
  int b;
};

typedef eval_if_local<flag_false<int>, chosen, other> selected_false;
typedef eval_if_local<flag_true<int>, chosen, other> selected_true;

int main()
{
  /* The condition selects the branch, so the derived object carries that
     branch's member. */
  selected_false low;
  selected_true high;
  low.b = 7;
  high.a = 9;
  return low.b != 7 || high.a != 9;
}
