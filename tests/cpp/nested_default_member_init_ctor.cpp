// A nested member's default member initializers must run against that
// subobject even when the outer object is a user-declared constructor.
#include <cstdio>

struct Nested
{
  long long value = 5;
  bool flag = true;
  long long after = value + 1;
  long long other = 9;
};

struct Outer
{
  long long first;
  long long second;
  Nested nested;

  Outer()
    : first(11)
    , second(22)
  {}
};

int main()
{
  Outer outer;
  printf("%lld %lld %lld %d %lld %lld\n",
         outer.first, outer.second, outer.nested.value,
         (int)outer.nested.flag, outer.nested.after, outer.nested.other);
  return outer.first == 11 && outer.second == 22
      && outer.nested.value == 5 && outer.nested.flag
      && outer.nested.after == 6 && outer.nested.other == 9 ? 0 : 1;
}
