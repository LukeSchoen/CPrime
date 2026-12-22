// The shipped hash containers: `std::unordered_map` and `std::unordered_set`.
// A node is allocated once and never moved, so a pointer into an element
// survives every other insert, erase and `reserve`; a hash that puts every key
// in one bucket still stores and finds them all.
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <cstdio>

struct OneBucket {
  size_t operator()(int) const { return 1; }
};

int main() {
  std::unordered_map<int, std::string, OneBucket> m;
  for (int i = 0; i < 8; i++) m[i] = "value";
  std::string* stable = &m[3];
  m.reserve(64);
  std::printf("%d %d\n", (int)m.size(), (int)(&m[3] == stable));
  std::printf("%d %d\n", (int)m.count(3), (int)m.count(99));
  std::printf("%d\n", (int)m.insert(std::pair<int, std::string>(3, "dup")).second);

  for (int i = 0; i < 8; i += 2) m.erase(i);
  int sum = 0;
  for (const auto& kv : m) sum += kv.first;    // 1 + 3 + 5 + 7
  std::printf("%d %d\n", (int)m.size(), sum);

  std::unordered_map<int, std::string, OneBucket> copy = m;
  copy[3] = "changed";
  std::printf("%d %d\n", (int)copy.size(), (int)(m[3] == "value"));

  std::unordered_set<std::string> s;
  std::printf("%d %d\n", (int)s.insert("one").second,
              (int)s.insert("one").second);
  s.insert("two");
  s.insert("three");
  const std::string* addr = &*s.find("one");
  s.reserve(200);
  std::printf("%d %d\n", (int)s.size(), (int)(addr == &*s.find("one")));
  std::unordered_set<std::string> scopy = s;
  scopy.erase("two");
  std::printf("%d %d\n", (int)scopy.size(), (int)s.size());
  int n = 0;
  for (const auto& k : s) { if (!k.empty()) n++; }
  s.clear();
  std::printf("%d %d\n", n, (int)s.empty());
  return 0;
}
