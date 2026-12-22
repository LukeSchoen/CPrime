// A non-type template parameter *pack* ([temp.variadic]): `template <int... Is>`
// and `template <char... C>` take a list of values, and `sizeof...(Pack)`
// answers how many were written.  This fence moved here from
// `tests/negative/value_pack.cpp` when the pack was accepted - the construct is
// no longer "owed", so a located diagnostic would now be the wrong answer.
// Still owed in this area, and still fenced where they are rejected: a fold over
// a value pack (`(Is + ...)`) and a value pack read inside a class template's
// body (`static constexpr int n = sizeof...(V);`).
extern "C" int printf(const char*, ...);

template <int... Is> int count_ints() { return sizeof...(Is); }
template <char... C> int count_chars() { return sizeof...(C); }
template <int... Is> int empty_pack() { return sizeof...(Is); }

template <int... Ns> struct Sum { int n; };

int main() {
  if (count_ints<1, 2, 3>() != 3) return 1;
  if (count_chars<'a', 'b'>() != 2) return 2;
  if (empty_pack<>() != 0) return 3;
  // A class template instantiates from a value pack too.
  Sum<1, 2, 3> s;
  s.n = 0;
  if (s.n != 0) return 4;
  printf("%d %d %d\n", count_ints<1, 2, 3>(), count_chars<'a', 'b'>(), empty_pack<>());
  return 0;
}
