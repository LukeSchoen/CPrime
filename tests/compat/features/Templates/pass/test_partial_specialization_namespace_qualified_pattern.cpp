/* A partial-specialization pattern may instantiate a namespace-qualified
   class template, and deduction runs through the qualifier: `ns::D<A,B>`
   matches `ns::D<int,char>` and binds A and B.  The qualifier is resolved in
   the namespace that holds the specialization, so `inner::D` written inside
   `outer` names `outer::inner::D`, and a name at global scope still resolves
   from there. */
// EXPECT_EXIT: 0

#include <type_traits>

namespace top { template<class A,class B> struct D {}; }
namespace outer { namespace inner { template<class A,class B> struct D {}; } }

namespace outer {
template<class T,class U> struct select;

template<class A,class B>
struct select<inner::D<A,B>,inner::D<B,A> > { typedef A type; };

template<class A,class B>
struct select<top::D<A,B>,top::D<B,A> > { typedef B type; };
}

static_assert(std::is_same<outer::select<outer::inner::D<int,char>,
                                         outer::inner::D<char,int> >::type,
                           int>::value,
              "a child namespace of the specialization's namespace resolves");
static_assert(std::is_same<outer::select<top::D<int,char>,
                                         top::D<char,int> >::type,
                           char>::value,
              "a global namespace resolves from inside another namespace");

int main() { return 0; }
