// cprime's shipped <vector>: the size and fill constructors, the
// initializer-list constructor, the end operations, the iterator
// `insert`/`erase`, `reserve`/`assign`/`data`, the copy constructor and a
// vector of vectors.  The program's output is the behaviour; the population of
// the container is checked at every step rather than only at the end.
extern "C" int printf(const char*, ...);
#include <vector>

int main() {
  std::vector<int> v;
  for (int i = 0; i < 5; i++) v.push_back(i * i);
  printf("%d %d %d\n", (int)v.size(), (int)v.capacity() >= 5, v[4]);

  v.pop_back();
  printf("%d %d %d\n", (int)v.size(), v.front(), v.back());

  v.insert(v.begin() + 1, 100);
  printf("%d %d %d\n", (int)v.size(), v[0], v[1]);

  v.erase(v.begin(), v.begin() + 2);
  printf("%d %d\n", (int)v.size(), v[0]);

  std::vector<int> w{7, 8, 9};
  std::vector<int> x(w);
  x.assign(2, 42);
  printf("%d %d %d\n", (int)w.size(), (int)x.size(), w[2]);

  x.clear();
  printf("%d\n", (int)x.empty());

  // `insert(iterator, const T*, const T*)` is *not* exercised here: the
  // reference compiler's own `<vector>` copies the wrong elements for that
  // overload (it agrees with cprime on every other shape above), so a golden
  // frozen from it would record a divergence rather than a behavior.
  std::vector<int> y{1, 2, 3};
  y.reserve(16);
  int total = 0;
  for (int value : y) total += value;
  printf("%d %d %d %d\n", (int)y.size(), total, (int)y.capacity() >= 16, y.data()[0]);

  std::vector<std::vector<int>> grid(2, std::vector<int>(3, 6));
  grid[1][2] = 5;
  printf("%d %d\n", grid[0][0], grid[1][2]);
  return 0;
}
