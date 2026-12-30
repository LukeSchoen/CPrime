// Instantiating a function template inside a loop emits a nested function body.
// Its own loop labels must not overwrite the enclosing function's continue
// target; a `continue` after that instantiation must still step the outer loop.
#include <cstdio>

struct Values {
  int data[2];

  template <typename T>
  auto sum_with(const T &extra) const {
    int sum = 0;
    for (int i = 0; i < 2; ++i) sum += data[i];
    return sum + (int)extra;
  }
};

int main(int argc, const char **argv) {
  (void)argv;
  Values values = {{1, 2}};
  int marker = argc;
  int total = 0;
  int guard = 0;
  int i = 0;
  if (marker == 101) marker++;
  if (marker == 102) marker++;
  if (marker == 103) marker++;
  if (marker == 104) marker++;
  if (marker == 105) marker++;

  for (; i < 4; ++i) {
    bool keep = values.sum_with(i) > 3;
    if (!keep) {
      if (++guard > 8) return 2;
      continue;
    }
    total += i;
  }
  printf("%d %d %d\n", total, guard, marker);
  return total == 6 && guard == 1 ? 0 : 1;
}
