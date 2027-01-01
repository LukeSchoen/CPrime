/* Two function templates whose template-heads are not equivalent are two
   templates, so the standard conditional-overloading idiom is legal even
   though the two function parameter lists are identical:

     template<class T, class U, enable_if_t<!is_same<T, U>::value, int> = 0>
     T conditional_static_cast(U value);
     template<class T, class U, enable_if_t<is_same<T, U>::value, int> = 0>
     T conditional_static_cast(U value);

   nlohmann/json.hpp:3981-3994 writes exactly that pair for
   `conditional_static_cast`, and the second definition reported
   `redefinition of template 'conditional_static_cast'` (json.hpp:3992).
   The declared type of a non-type template parameter is compared here only
   when both declarations' types resolve; a type naming the template's own
   parameters cannot resolve, so the pair was treated as one redeclared
   template.  A dependent type is now compared by its spelling with the
   template parameters renamed onto the previous declaration's, which is the
   rule for function templates: identical template parameter lists, except
   that a token naming a parameter may name the corresponding one instead.
   The `renamed` pair below is the same template declared twice and must stay
   one template - it would be an ambiguous call, or an undefined symbol, if
   the two declarations were taken for two templates. */
// EXPECT_EXIT: 0

#include <type_traits>

using std::enable_if_t;

template<class T, class U, enable_if_t<!std::is_same<T, U>::value, int> = 0>
T conditional_static_cast(U value)
{
  return static_cast<T>(value);
}

template<class T, class U, enable_if_t<std::is_same<T, U>::value, int> = 0>
T conditional_static_cast(U value)
{
  return value;
}

/* One template, declared twice with different parameter names. */
template<class First, class Second,
         enable_if_t<!std::is_same<First, Second>::value, int> = 0>
void renamed(Second value);

template<class A, class B, enable_if_t<!std::is_same<A, B>::value, int> = 0>
void renamed(B value) {}

int main()
{
  if (conditional_static_cast<long>(3) != 3) return 1;
  int same = 4;
  if (conditional_static_cast<int>(same) != 4) return 2;
  renamed<int>(3.0);
  return 0;
}
