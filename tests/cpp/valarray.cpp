#include <valarray>
#include <algorithm>
#include <cstddef>

static int bump(int value) { return value + 1; }

int main() {
  std::valarray<int> value;
  value.resize(4);
  for (size_t i = 0; i < value.size(); ++i) value[i] = (int)i;
  std::valarray<int> doubled = value * 2;
  std::valarray<int> sum = doubled + value;
  if (sum[2] != 6 || sum.apply(bump)[0] != 1) return 1;
  std::valarray<int> shifted = value.shift(1);
  std::valarray<int> rotated = value.cshift(-1);
  if (shifted[0] != 1 || rotated[0] != 3) return 2;
  value[std::slice(1, 2, 1)] = 9;
  if (value[1] != 9 || value[2] != 9) return 3;
  std::valarray<int> picked = value[std::slice(1, 2, 1)];
  if (picked.size() != 2 || picked[1] != 9) return 4;
  std::valarray<bool> keep = (value == 9);
  std::valarray<int> masked = value[keep];
  if (masked.size() != 2) return 5;
  return 0;
}
