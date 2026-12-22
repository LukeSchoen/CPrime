// `std::multimap` and `std::multiset`: the sorted associative containers that
// keep equal keys, in insertion order.  Every key is kept (insert always adds a
// node), `count`/`equal_range` answer the whole equal group, and an in-order
// walk reads that group back in the order it was inserted.  This is the
// behaviour `test_multimap_operations` in CPrime's tree requires of a
// recursive multimap (boost::date_time's string_parse_tree).
#include <map>
#include <set>
#include <string>
#include <cstdio>

int main() {
  std::multimap<int, std::string> values;
  values.insert(std::make_pair(1, std::string("a")));
  values.insert(std::make_pair(2, std::string("b")));
  values.insert(std::make_pair(1, std::string("c")));
  values.insert(std::make_pair(1, std::string("d")));
  std::printf("%d %d %d %d\n", (int)values.size(), (int)values.count(1),
              (int)values.count(2), (int)values.count(3));

  std::string order;
  for (std::multimap<int, std::string>::iterator it = values.begin();
       it != values.end(); ++it)
    order += it->second;
  std::printf("%s\n", order.c_str());

  std::printf("%s %s\n", values.lower_bound(1)->second.c_str(),
              values.upper_bound(1)->second.c_str());
  int in_range = 0;
  for (std::multimap<int, std::string>::iterator it = values.equal_range(1).first;
       it != values.equal_range(1).second; ++it)
    ++in_range;
  std::printf("%d\n", in_range);

  std::printf("%d %d %d\n", (int)values.erase(1), (int)values.size(),
              (int)values.count(2));

  std::multimap<int, std::string> copy(values);
  std::printf("%d %s\n", (int)copy.size(), copy.begin()->second.c_str());
  copy.clear();
  std::printf("%d\n", (int)copy.empty());

  // The same shape with a `multiset` of plain keys: duplicates are kept, and
  // `find`/`lower_bound` see the first instance, `upper_bound` the one past the
  // group.
  std::multiset<int> ms;
  for (int i = 0; i < 3; i++) ms.insert(5);
  ms.insert(7);
  ms.insert(5);
  std::printf("%d %d %d %d\n", (int)ms.size(), (int)ms.count(5),
              (int)ms.count(7), (int)ms.count(6));
  int seen = 0;
  for (std::multiset<int>::iterator it = ms.lower_bound(5);
       it != ms.upper_bound(5); ++it)
    seen += *it;
  std::printf("%d %d\n", seen, (int)ms.erase(5));
  std::printf("%d %d\n", (int)ms.size(), *ms.begin());
  return 0;
}
