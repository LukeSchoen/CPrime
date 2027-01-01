#include <memory>

int main() {
  std::shared_ptr<int[]> values(new int[3]{1, 2, 3});
  values[2] = 4;
  return values[0] == 1 && values[2] == 4 && values.use_count() == 1 ? 0 : 1;
}
