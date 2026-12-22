// Pack expansion inside an unsized array initializer: grouping parentheses
// hide the pattern's comma from the array's element count.
#include <cstdio>

static int Take(int value) { return value; }

template <typename... Args>
int Count(Args&&... args) {
  static_assert(sizeof...(args) == 25, "pack length");
  int values[] = {(Take(args), 0)...};
  (void)values;
  return (int)sizeof...(args);
}

int main() {
  int count = Count(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
                    12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24);
  std::printf("%d\n", count);
  return count == 25 ? 0 : 1;
}
