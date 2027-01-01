/* An unqualified call in a class template specialization's own body sees a
   member function template declared there.  The member is filed under the
   specialization's token, not the primary template's name, so the
   static-member-template probe has to read the class's own declarations: the
   explicit and partial specializations below both reported
   `function 'test' is undeclared`, which is what stopped the consumer probe
   at boost/date_time/gregorian/parsers.hpp on boost::tokenizer's
   `boost::is_convertible`. */
// EXPECT_EXIT: 0

template <class T> struct impl;

template <> struct impl<int> {
  template <class F> static int test(F f) { return (int)sizeof(f) - 4; }
  static const bool value = sizeof(test(0)) == sizeof(int);
};

template <class T> struct partial;

template <class T> struct partial<T *> {
  template <class F> static int test(F f) { return (int)sizeof(f) - 4; }
  static const bool value = sizeof(test(0)) == sizeof(int);
  static int call() { return test(0); }
};

int main() {
  if (!impl<int>::value) return 1;
  if (!partial<int *>::value) return 2;
  if (partial<int *>::call() != 0) return 3;
  if (impl<int>::test(0) != 0) return 4;
  return 0;
}
