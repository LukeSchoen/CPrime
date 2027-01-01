// EXPECT_EXIT: 0
// <iterator> published size/empty/data but no begin/end at all, so the
// [iterator.range] accessors could not be spelled: json.hpp's object
// iteration macros call std::begin(m)/std::end(m) (json.hpp:2565), and its
// valarray from_json and to_json call std::begin/std::end on the element
// container.
#include <iterator>
#include <vector>
#include <cstddef>

int main()
{
  std::vector<int> values(3);
  values[0] = 1;
  values[1] = 2;
  values[2] = 3;

  int total = 0;
  for (std::vector<int>::iterator it = std::begin(values); it != std::end(values); ++it)
    total += *it;
  if (total != 6) return 1;

  const std::vector<int> &readonly = values;
  if (std::cbegin(readonly) != std::cend(readonly) - 3) return 2;
  if (std::end(readonly) - std::begin(readonly) != 3) return 3;

  int array[4] = {1, 2, 3, 4};
  if (std::end(array) - std::begin(array) != 4) return 4;
  if (*std::begin(array) != 1 || *(std::end(array) - 1) != 4) return 5;
  if (*std::rbegin(array) != 4) return 6;
  if (std::rend(array) - std::rbegin(array) != 4) return 7;
  if (std::empty(readonly) || std::size(readonly) != 3) return 8;
  return 0;
}
