// EXPECT_EXIT: 0
/* json.hpp:19544 selects std::less<> as its object comparator, and
   json.hpp:19559 names std::vector<basic_json, AllocatorType<basic_json>>.
   The runtime less template took a required type and vector took no allocator,
   so those valid template-ids stopped at the header even though the rest of
   the declarations were available. */
#include <map>
#include <vector>

int main()
{
  std::less<> compare;
  if (compare(2, 1)) return 1;
  if (!compare(1, 2)) return 2;

  std::vector<int, std::allocator<int> > values;
  values.push_back(7);
  if (values.size() != 1) return 3;
  if (values[0] != 7) return 4;
  return 0;
}
