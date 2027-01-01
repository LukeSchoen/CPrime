// EXPECT_EXIT: 0
// An out-of-class member of a class template with a placeholder return type
// deduces its result from the body.  The deduced class type must replace the
// declaration's placeholder in the call interface when the result is assigned
// to an existing object of that class type.
template<int N>
struct Holder
{
  struct Result
  {
    int value;
  };

  auto Get(int level);
};

template<int N>
auto Holder<N>::Get(int level)
{
  Result result;
  result.value = level;
  return result;
}

using holder = Holder<8>;

int main()
{
  holder instance;
  holder::Result result;
  result = instance.Get(7);
  return result.value == 7 ? 0 : 1;
}
