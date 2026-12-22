// The shipped <type_traits> subset, exercised through the traits a program
// reaches for first.  Underneath is the whole wave-two machinery: a class
// template with a non-type parameter (integral_constant), partial
// specializations that constrain a shape (is_same, is_const, is_pointer,
// is_lvalue_reference, is_array) and value-parameter patterns (enable_if,
// conditional).
//
// Note for a reviewer: when this file is compiled by CPrime as the oracle, its
// *own* <type_traits> is picked up instead of the shipped one, so the values
// here are deliberately the intersection of the two headers - the point is that
// both agree.
#include <type_traits>
extern "C" int printf(const char*, ...);

enum class Code : unsigned char { value = 7 };
union Union { int value; };
struct Plain { int value; };

int main() {
  printf("%d %d\n", (int)std::is_same<int, int>::value,
         (int)std::is_same<int, char>::value);
  printf("%d %d %d\n", (int)std::is_const<const int>::value,
         (int)std::is_const<int>::value, (int)std::is_pointer<int*>::value);
  printf("%d %d\n", (int)std::is_lvalue_reference<int&>::value,
         (int)std::is_lvalue_reference<int>::value);
  printf("%d %d %d\n", (int)std::is_integral<int>::value,
         (int)std::is_integral<double>::value,
         (int)std::is_floating_point<float>::value);
  printf("%d %d\n", (int)std::is_arithmetic<int>::value,
         (int)std::is_arithmetic<int*>::value);
  printf("%d %d\n", (int)std::is_array<int[3]>::value,
         (int)std::is_array<int*>::value);
  printf("%d %d\n", (int)std::true_type::value, (int)std::false_type::value);

  // `is_convertible`: the implicit conversion sequence the overload table would
  // use.  `int` does not reach a pointer, `void*` does not reach `int*`, and a
  // const pointee is never dropped - each of those is a wrong answer this
  // compiler used to give (`build/ic1.cpp`).
  printf("%d %d %d\n", (int)std::is_convertible<int, double>::value,
         (int)std::is_convertible<int, void*>::value,
         (int)std::is_convertible<double, int>::value);
  printf("%d %d %d\n", (int)std::is_convertible<int*, void*>::value,
         (int)std::is_convertible<void*, int*>::value,
         (int)std::is_convertible<int*, const int*>::value);
  printf("%d %d\n", (int)std::is_convertible<int, char>::value,
         (int)std::is_convertible<int[3], int*>::value);

  // The class/enum/union questions and signedness: the compiler's own predicates
  // for the first three, and a table over the arithmetic types for signedness
  // (a `bool` is unsigned and not signed; `char` is signed on this target).
  printf("%d %d %d\n", (int)std::is_enum<Code>::value, (int)std::is_class<Plain>::value,
         (int)std::is_union<Union>::value);
  printf("%d %d %d\n", (int)std::is_enum<int>::value, (int)std::is_class<Union>::value,
         (int)std::is_union<Plain>::value);
  printf("%d %d %d\n", (int)std::is_signed<int>::value, (int)std::is_signed<unsigned>::value,
         (int)std::is_signed<char>::value);
  printf("%d %d %d\n", (int)std::is_unsigned<unsigned>::value, (int)std::is_unsigned<bool>::value,
         (int)std::is_unsigned<int>::value);
  printf("%d %d\n", (int)std::is_enum_v<Code>, (int)std::is_signed_v<float>);

  // Value parameters choosing a type, and the type-manipulation traits.
  std::enable_if<true, int>::type a = 5;
  std::conditional<true, int, char>::type b = 6;
  std::remove_const<const int>::type c = 7;
  std::remove_pointer<int*>::type p = 0;
  std::remove_reference<int&>::type r = 8;
  std::decay<int&>::type d = 9;
  printf("%d %d %d %d %d %d\n", a, b, c, (int)(p == 0), r, d);

  typedef std::integral_constant<int, 7> seven;
  printf("%d\n", (int)seven::value);
  return 0;
}
