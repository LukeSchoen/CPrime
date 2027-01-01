/* A member function template whose return type is a leading
   `decltype(call())` keeps the name it declares.  The scan that finds the
   member name of an inline member template looked only at angle depth, so the
   called identifier inside the decltype operand was taken for the function
   name: `template<class T> static decltype(value()) test(int);` was
   filed as `value`, and the call reported `'test' undeclared` (or silently
   selected the ellipsis overload).  Boost's `is_convertible_basic_impl`
   declares `checker<To>::_m_check(To, int)` exactly this way, so
   `boost::is_convertible<Class, Class>` answered false for class types and
   the iterator/traversal metafunctions the consumer probe replays picked a
   `void` branch.
   The decltype-returning member returns `payload` (one byte) while the
   ellipsis overload returns `int`, so the call's size proves which one was
   selected. */
// EXPECT_EXIT: 0

struct payload
{
};

static payload value();

struct probe
{
  static int two_bytes(...);

  template <class T>
  static decltype(value()) test(int);

  static const int selected = sizeof(test<int>(0));
};

int main()
{
  return probe::selected == 1 ? 0 : 1;
}
