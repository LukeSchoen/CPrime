// EXPECT_EXIT: 0
// <algorithm> published no non-modifying sequence query and no binary search,
// so each call fell back to an implicit declaration and the link reported the
// joined '__cpc_ns_std_...' name missing.  Consumers call them through an
// iterator pair, so this covers all_of/any_of/none_of, count/count_if,
// min_element and binary_search over a pointer range (json.hpp and others use
// the last four).
#include <algorithm>

int main()
{
  int values[4] = {1, 3, 3, 5};
  int *first = values;
  int *last = values + 4;

  if (!std::all_of(first, last, [](int value) { return value > 0; })) return 1;
  if (std::all_of(first, last, [](int value) { return value > 1; })) return 2;
  if (!std::any_of(first, last, [](int value) { return value == 3; })) return 3;
  if (std::any_of(first, last, [](int value) { return value < 0; })) return 4;
  if (!std::none_of(first, last, [](int value) { return value < 0; })) return 5;
  if (std::none_of(first, last, [](int value) { return value == 1; })) return 6;

  if (std::count(first, last, 3) != 2) return 7;
  if (std::count(first, last, 9) != 0) return 8;
  if (std::count_if(first, last, [](int value) { return value > 1; }) != 3) return 9;

  if (std::min_element(first, last) != first) return 10;
  if (std::min_element(last, last) != last) return 11;
  if (std::min_element(first, last, [](int a, int b) { return a > b; }) != last - 1) return 12;

  if (!std::binary_search(first, last, 3)) return 13;
  if (std::binary_search(first, last, 4)) return 14;
  if (!std::binary_search(first, last, 1, [](int a, int b) { return a < b; })) return 15;

  return 0;
}
