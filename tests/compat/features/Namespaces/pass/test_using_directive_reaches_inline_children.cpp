// EXPECT_EXIT: 0
// EXPECT_COMPILE_ARGS: -std=c++17
// An inline namespace's members are members of the enclosing namespace, so a
// using-directive that nominates the enclosing namespace must reach them too.
// That includes an inline chain (`chrono::literals::chrono_literals`) and a
// user-defined literal operator, not just an ordinary function.

namespace api
{
  inline namespace v1
  {
    int f () { return 1; }

    constexpr unsigned long long operator "" _k (unsigned long long v)
    {
      return v;
    }
  }
}

namespace chrono
{
  inline namespace literals
  {
    inline namespace chrono_literals
    {
      constexpr unsigned long long operator "" s (unsigned long long v)
      {
        return v;
      }
    }
  }
}

using namespace api;
using namespace chrono;

int main ()
{
  if (f () != 1)
    return 1;
  if (7_k != 7)
    return 2;
  if (5s != 5)
    return 3;
  return 0;
}
