// The shipped <algorithm>, <iterator> and <numeric>: a search, a count (through
// `iterator_traits`), an accumulation, a fill, a transform and clamp.  The
// iterators are pointers, which is the shape the algorithms are built on and the
// one the range accessors would hand back.
#include <algorithm>
#include <iterator>
#include <numeric>
extern "C" int printf(const char*, ...);

int main() {
  int a[5] = {3, 1, 4, 1, 5};
  int* first = a;
  int* last = a + 5;
  printf("%d\n", (int)*std::min_element(first, last));
  printf("%d\n", (int)std::count(first, last, 1));
  printf("%d\n", (int)std::accumulate(first, last, 0));
  printf("%d\n", (int)std::clamp(7, 0, 3));
  int doubled[5];
  std::transform(first, last, doubled, [](int v) { return v * 2; });
  printf("%d\n", (int)std::accumulate(doubled, doubled + 5, 0));
  int b[5];
  std::fill(b, b + 5, 2);
  printf("%d\n", (int)std::accumulate(b, b + 5, 0));
  return 0;
}
