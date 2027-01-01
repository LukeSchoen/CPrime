#include <memory>

int main() {
  std::unique_ptr<int> scalar = std::make_unique<int>(1);
  std::unique_ptr<int[]> array = std::make_unique<int[]>(3);
  array[0] = 2;
  array[2] = 4;
  return *scalar == 1 && array[0] + array[2] == 6 ? 0 : 1;
}
