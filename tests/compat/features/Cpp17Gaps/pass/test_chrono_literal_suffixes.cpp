// EXPECT_COMPILE_ARGS: -std=c++17
// C++17 gap probe: chrono_literals.  The standard's duration literals are
// user-defined literals whose suffixes do not start with `_`, so the lexer has
// to hand `5s` and `500ms` to the expression parser, and unqualified lookup
// has to reach the operators the using-directive nominates
// (std::literals::chrono_literals).

#include <chrono>

using namespace std::chrono_literals;

int main()
{
  auto d = 5s;
  if (d.count() != 5) return 1;
  if ((500ms).count() != 500) return 2;
  if ((7us).count() != 7) return 3;
  if ((9ns).count() != 9) return 4;
  if ((2h).count() != 2) return 5;
  if ((3min).count() != 3) return 6;
  if (d != std::chrono::seconds(5)) return 7;
  if (std::chrono::duration_cast<std::chrono::milliseconds>(d).count() != 5000)
    return 8;
  if ((2.5s).count() != 2.5) return 9;
  return 0;
}
