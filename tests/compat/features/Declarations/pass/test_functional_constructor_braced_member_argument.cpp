/* A functional construction in an out-of-line member may take a braced
   aggregate argument whose elements name the implicit receiver:
   `Outer({ 1, m_a })`.  Ranking that argument replays the initializer in the
   caller's own context, so it must still see `this`; the replay used to detach
   the synthetic receiver with the local stack, reject the `Inner` conversion
   and then initialize `Outer` directly from the two elements. */
// EXPECT_EXIT: 0

struct Inner
{
  int x, y;
};

struct Outer
{
  int m_a;

  Outer() : m_a(0) {}
  Outer(const Inner &value) : m_a(value.y) {}

  Outer Make() const;
};

Outer Outer::Make() const
{
  return Outer({ 1, m_a });
}

int main()
{
  Outer outer;
  outer.m_a = 7;
  Outer made = outer.Make();
  return made.m_a == 7 ? 0 : 1;
}
