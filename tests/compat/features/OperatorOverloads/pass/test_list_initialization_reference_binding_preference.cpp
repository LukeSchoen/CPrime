// EXPECT_COMPILE_ARGS: -std=c++17
// List-initializing a class whose constructors differ only in binding an
// rvalue reference versus a const lvalue reference must select the rvalue
// reference ([over.ics.rank]/3.2.3).  The list-initialization constructor
// search used to report "ambiguous constructor in list-initialization" for
// both the braced argument and the null pointer constant forms.

struct Key
{
  int a;
  int b;
};

struct Value {};

struct Ptr {};
typedef Ptr *Pointer;

struct Pair
{
  Pair(const Key &k, const Value &v) : m_tag(0) {}
  Pair(const Key &k, Value &&v) : m_tag(1) {}
  Pair(Key &&k, const Value &v) : m_tag(2) {}
  Pair(Key &&k, Value &&v) : m_tag(3) {}
  int m_tag;
};

struct PointerPair
{
  PointerPair(const Key &k, const Pointer &v) : m_tag(0) {}
  PointerPair(const Key &k, Pointer &&v) : m_tag(1) {}
  PointerPair(Key &&k, const Pointer &v) : m_tag(2) {}
  PointerPair(Key &&k, Pointer &&v) : m_tag(3) {}
  int m_tag;
};

int main()
{
  Pair p = { { 1, 2 }, Value() };
  PointerPair q = { { 1, 2 }, nullptr };
  return p.m_tag == 3 && q.m_tag == 3 ? 0 : 1;
}
