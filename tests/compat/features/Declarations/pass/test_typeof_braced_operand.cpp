/* A braced functional construction is a valid typeof operand: `S{1}` is an
   expression, never a declarator, so `__typeof__(S{1})` names S.  The
   parenthesized half of the same reading is `test_typeof_call_operand.cpp`;
   a braced group used to fall through to the declarator reading and report
   `')' expected (got '{')`. */
// EXPECT_EXIT: 0

struct Braced
{
  Braced(int value) : v(value) {}
  int v;
};

template <class T>
struct Box
{
  Box(T value) : stored(value) {}
  T stored;
};

typedef Box<int> ClXml;

/* The exact reported shape, a struct tag and a template-instantiation alias. */
typedef __typeof__(Braced{1}) SameBraced;
typedef __typeof__(ClXml{2}) SameBox;

int main()
{
  SameBraced a = Braced{3};
  SameBox b = ClXml{4};
  return a.v == 3 && b.stored == 4 ? 0 : 1;
}
