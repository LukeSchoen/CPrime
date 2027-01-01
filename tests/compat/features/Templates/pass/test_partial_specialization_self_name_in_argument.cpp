/* A partial specialization's body names its own class template inside a
   template-id argument, and that explicit template-id is a fresh lookup of
   the primary, not the selected partial specialization: `common_type<R1,R2>`
   below must match `common_type<int,char>` against the primary's parameter
   list rather than against the specialization's own four parameters.  The
   unqualified and the namespace-qualified spelling both name the primary. */
// EXPECT_EXIT: 0

#include <type_traits>

namespace outer { namespace inner { template <class A, class B> struct D {}; } }

namespace outer {
template <class...> struct common_type { typedef int type; };

template <class R1, class P1, class R2, class P2>
struct common_type<inner::D<R1, P1>, inner::D<R2, P2> > {
  typedef inner::D<typename common_type<R1, R2>::type, P1> type;
  typedef inner::D<typename outer::common_type<R1, R2>::type, P1> qualified_type;
};
}

static_assert(std::is_same<
                  outer::common_type<outer::inner::D<int, float>,
                                     outer::inner::D<char, double> >::type,
                  outer::inner::D<int, float> >::value,
              "an unqualified argument-list reference to the primary resolves");
static_assert(std::is_same<
                  outer::common_type<outer::inner::D<int, float>,
                                     outer::inner::D<char, double> >::qualified_type,
                  outer::inner::D<int, float> >::value,
              "a qualified argument-list reference to the primary resolves");

int main() { return 0; }
