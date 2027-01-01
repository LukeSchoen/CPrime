/* A member alias template declared inside a class body is a type, but it only
   becomes a typedef once its own arguments are bound.  The qualified-name
   paths (`Q<int>::fn<char>`, the `template`-disambiguated spelling, and a
   base-clause use) read the member as an ordinary nested typedef and reported
   `nested template type member '...::fn' must be a typedef`, which stopped the
   consumer at boost/mp11's `mp_quote::fn`.  Each specialization's alias must
   bind its own arguments: the class body's alias is registered once, so two
   specializations of the same template cannot share one instance.  A
   parameter's default, including one that names the enclosing template's own
   parameter, binds at the use site too. */
// EXPECT_EXIT: 0

struct Plain
{
  template<class T> using identity = T;
};

template<template<class...> class F> struct Quote
{
  template<class... T> using fn = F<T...>;
};

template<class T, class U> struct Pair
{
  typedef T first;
  typedef U second;
};

template<class... T> struct Bag
{
  int tag;
};

template<class T> struct Defaulted
{
  template<class U = T> using same = U;
  template<class U = Pair<int, T> > using boxed = U;
};

typedef Quote<Pair> QuotedPair;

Plain::identity<int> plain_value;
Quote<Pair>::fn<char, int> direct_pair;
QuotedPair::fn<int, char> typedef_pair;
Quote<Bag>::template fn<int, char> templated;
Quote<Bag>::fn<char> single_pack;
Defaulted<char>::same<> defaulted_same;
Defaulted<char>::boxed<> defaulted_boxed;

typedef Quote<Pair>::fn<int, char> through_typedef;
through_typedef through_value;

struct Derived : Quote<Bag>::template fn<int, char>
{
};

int main()
{
  if (sizeof(plain_value) != sizeof(int)) return 1;
  if (sizeof(direct_pair) != sizeof(Pair<char, int>)) return 2;
  if (sizeof(typedef_pair) != sizeof(Pair<int, char>)) return 3;
  if (sizeof(templated) != sizeof(Bag<int, char>)) return 4;
  if (sizeof(single_pack) != sizeof(Bag<char>)) return 5;
  if (sizeof(through_value) != sizeof(Pair<int, char>)) return 6;
  if (sizeof(Derived) != sizeof(Bag<int, char>)) return 7;
  if (sizeof(defaulted_same) != sizeof(char)) return 8;
  if (sizeof(defaulted_boxed) != sizeof(Pair<int, char>)) return 9;
  return 0;
}
