// EXPECT_EXIT: 0
// <algorithm> published no removing algorithm, so `std::remove` fell back to
// <cstdio>'s `remove(const char*)` and the call reported `implicit declaration
// of function '__cpc_ns_std_remove'`.  nlohmann/json.hpp writes exactly the
// vector shape below (`std::remove(number_buffer.begin(), ...)`).  The two
// [alg.remove] algorithms are covered here: the iterator pair json.hpp uses
// and the array spelling of remove_if.
#include <algorithm>
#include <vector>

int main()
{
  std::vector<int> values;
  values.push_back(1);
  values.push_back(2);
  values.push_back(1);
  values.push_back(3);
  std::vector<int>::iterator end = std::remove(values.begin(), values.end(), 1);
  if (end - values.begin() != 2) return 1;
  if (values[0] != 2 || values[1] != 3) return 2;

  int numbers[4] = {4, 5, 6, 5};
  int *kept = std::remove_if(numbers, numbers + 4,
                             [](int value) { return value == 5; });
  if (kept - numbers != 2) return 3;
  if (numbers[0] != 4 || numbers[1] != 6) return 4;

  return 0;
}
