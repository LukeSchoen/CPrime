// The shipped ordered containers: `std::set` and `std::map` over a treap.
// Nodes are never moved, so an address taken from an element survives every
// other insert and erase; a run of ascending keys stays O(log n) deep, so
// insertion order does not build a chain.
#include <set>
#include <map>
#include <string>
#include <cstdio>

struct CountingLess {
  static int calls;
  bool operator()(int a, int b) const { ++calls; return a < b; }
};
int CountingLess::calls = 0;

int main() {
  std::set<int> s;
  for (int i = 0; i < 16; i++) s.insert(i);
  s.insert(3);                     // a duplicate is not stored
  std::printf("%d %d %d\n", (int)s.size(), (int)s.count(4), (int)s.count(99));

  int sum = 0;
  for (int v : s) sum += v;        // in order, however the treap is shaped
  std::printf("%d\n", sum);

  for (int i = 0; i < 16; i += 2) s.erase(i);
  int n = 0;
  for (std::set<int>::iterator it = s.begin(); it != s.end(); ++it) n++;
  std::printf("%d %d\n", (int)s.size(), n);

  std::map<int, std::string, CountingLess> m;
  for (int i = 0; i < 500; i++) m[i] = "item";
  std::string* stable = &m[251];
  for (int i = 0; i < 500; i += 2) m.erase(i);
  std::printf("%d %d %d\n", (int)m.size(), (int)(&m[251] == stable),
              (int)(m[251] == "item"));
  std::printf("%d %d\n", m.lower_bound(201)->first, m.upper_bound(201)->first);
  auto last = m.end();
  --last;
  std::printf("%d\n", last->first);
  std::printf("%d\n", CountingLess::calls > 0);
  return 0;
}

