#include <cstdio>

template <typename T>
const char* dependent(T, typename T::type)
{
  return __PRETTY_FUNCTION__;
}

struct Value
{
  typedef int type;
};

template <class T>
struct Box
{
  template <class U>
  static const char* convert(U);
};

template <>
template <>
const char* Box<double>::convert(int)
{
  return __PRETTY_FUNCTION__;
}

template <class T>
void scalar(T)
{
  std::printf("%s\n", __PRETTY_FUNCTION__);
}

int main()
{
  std::printf("%s\n", dependent(Value(), 1));
  std::printf("%s\n", Box<double>::convert(2));
  scalar(0.0f);
  return 0;
}
