// EXPECT_COMPILE_ARGS: -std=c++17
// C++17 gap probe: mixed-period duration arithmetic.  <chrono>'s operator+
// and operator- were declared for a single period, so two durations of
// different periods were rejected even though C++17 defines both operators for
// any pair with a common type.

#include <chrono>

using namespace std::chrono;
using namespace std::chrono_literals;

typedef decltype(5s + 500ms) mixed_sum;
static_assert(std::is_same<mixed_sum, milliseconds>::value,
              "the common type of seconds and milliseconds is milliseconds");

int main()
{
  auto sum = 5s + 500ms;
  if (sum.count() != 5500) return 1;
  auto difference = seconds(5) - milliseconds(500);
  if (difference.count() != 4500) return 2;
  auto minute_sum = minutes(1) + seconds(30);
  if (minute_sum.count() != 90) return 3;
  auto scaled = 1.5s + 500ms;
  if (scaled.count() != 2000) return 4;
  auto same = 5s + 5s;
  if (same.count() != 10) return 5;
  return 0;
}
