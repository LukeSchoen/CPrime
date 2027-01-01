/* Replaying a class template's own head skipped its source argument list with
   an angle counter that ignored parentheses, brackets and braces.  A `>` or
   `>>` inside a parenthesized expression in that list is an operator, not a
   list closer, so the scan stopped early: the rest of the pattern became the
   replayed class body and the specialization was never defined, which is what
   made
   boost::binary_op_detail::has_right_shift_dc_imp<T, unsigned short, void>
   re-materialize until the compiler overflowed its stack (reached from
   boost::has_right_shift in boost/type_traits/detail/has_binary_operator.hpp
   through its
   `make_void<decltype(declval<add_reference<T>::type>() >> ...)>::type`
   partial specialization).
   The scan now counts angles only outside parentheses, brackets and braces. */
// EXPECT_EXIT: 0

struct false_t
{
  static const bool value = false;
};

struct true_t
{
  static const bool value = true;
};

template <class...>
struct make_void
{
  typedef void type;
};

template <class T, class U, class = void>
struct dc_imp : false_t
{
};

/* The third argument deduces `void` through a parenthesized shift
   expression, exactly like the detection idiom's partial specialization. */
template <class T, class U>
struct dc_imp<T, U, typename make_void<decltype(T() >> U())>::type> : true_t
{
};

int main()
{
  /* `int() >> unsigned short()` is a valid shift, so the partial
     specialization is selected and the instance must be complete. */
  return dc_imp<int, unsigned short>::value ? 0 : 1;
}
