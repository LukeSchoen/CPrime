// The <algorithm> additions the vector bucket reached for: the binary searches
// (with the comparator overload a container ordered by something other than
// `operator<` needs), the removing algorithms, and the heap operations that a
// priority queue is built out of.
extern "C" int printf(const char*, ...);
#include <algorithm>
#include <vector>

static bool descending(int a, int b) { return a > b; }

int main() {
  int rising[7] = {1, 3, 3, 5, 7, 9, 11};
  int* lo = std::lower_bound(rising, rising + 7, 3);
  int* hi = std::upper_bound(rising, rising + 7, 3);
  printf("%d %d %d\n", (int)(lo - rising), (int)(hi - rising), *lo);

  std::vector<int> falling{9, 7, 5, 3, 1};
  int lo2 = *std::lower_bound(falling.begin(), falling.end(), 5, descending);
  int hi2 = *std::upper_bound(falling.begin(), falling.end(), 5, descending);
  int at8 = (int)(std::lower_bound(falling.begin(), falling.end(), 8, descending)
                  - falling.begin());
  printf("%d %d %d\n", lo2, hi2, at8);

  std::vector<int> values{1, 2, 1, 3, 1};
  std::vector<int>::iterator live = std::remove(values.begin(), values.end(), 1);
  printf("%d %d %d\n", (int)(live - values.begin()), values[0], values[1]);

  int numbers[4] = {4, 5, 6, 5};
  int* kept = std::remove_if(numbers, numbers + 4,
                             [](int value) { return value == 5; });
  printf("%d %d %d\n", (int)(kept - numbers), numbers[0], numbers[1]);

  int heap[6] = {3, 1, 7, 2, 9, 5};
  std::make_heap(heap, heap + 6);
  printf("%d %d\n", heap[0], (int)std::is_heap(heap, heap + 6));
  std::sort_heap(heap, heap + 6);
  int ordered = 1;
  for (int i = 1; i < 6; i++) if (heap[i - 1] > heap[i]) ordered = 0;
  printf("%d %d %d\n", heap[0], heap[5], ordered);
  return 0;
}
