/* A template template-parameter whose own parameter list ends in a pack was
   rejected whenever the argument template's parameter count was exactly the
   fixed prefix, i.e. the one case where the pack would have to be empty.
   nlohmann/json.hpp:3385-3387 declares exactly that shape -
   `template<typename U, typename... Args> class ArrayType = std::vector`
   beside `template<typename U, typename V, typename... Args> class ObjectType
   = std::map` - and json.hpp:3408 writes `using json = basic_json<>;`, so
   parameter 2 reported `template argument does not match parameter 2 of
   'basic_json'` because the runtime's `std::vector` takes one parameter and
   the matcher demanded an argument-template parameter for the pack itself.
   The pack may be empty; a fixed signature parameter with no
   argument-template parameter to fill it stays a mismatch.  A pack that has
   arguments to absorb (`std::map`) matched before and still does. */
// EXPECT_EXIT: 0

#include <map>
#include <vector>

/* The consumer's parameter list, with a one-parameter item type in place of
   `StringType` so the empty-pack match is exercised twice. */
namespace consumer
{
  template<class T> struct item { T value; };

  template<template<class U, class V, class... Args> class ObjectType = std::map,
           template<class U, class... Args> class ArrayType = std::vector,
           template<class U, class... Args> class ItemType = item,
           class NumberType = long>
  struct basic_json
  {
    ObjectType<int, int> pairs;      /* the pack absorbs the comparator and
                                        allocator arguments */
    ArrayType<int> numbers;          /* the pack is empty */
    ItemType<char> one;              /* the pack is empty */
    NumberType number;
  };

  typedef basic_json<> defaults;
}

/* The same match written out by hand, with a one-parameter argument template
   and with one that has a parameter for the pack to absorb. */
template<class K, class V> struct table { };

template<template<class U, class... Args> class P> struct one_holder
{
  P<int> value;
};

template<template<class U, class... Args> class P> struct two_holder
{
  P<int, char> value;
};

typedef one_holder<std::vector> vector_holder;
typedef two_holder<table> table_holder;

int main()
{
  consumer::defaults value;
  value.numbers.push_back(3);
  value.numbers.push_back(4);
  value.pairs[1] = 2;
  value.one.value = 'x';
  value.number = 5;
  if (value.numbers.size() != 2) return 1;
  if (value.one.value != 'x') return 2;
  if (value.pairs[1] != 2) return 3;
  if (value.number != 5) return 4;

  vector_holder numbers;
  numbers.value.push_back(6);
  if (numbers.value.size() != 1) return 5;

  table_holder cells;
  if (sizeof(cells) == 0) return 6;
  return 0;
}
