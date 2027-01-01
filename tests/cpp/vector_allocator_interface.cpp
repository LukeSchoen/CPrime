#include <memory>
#include <vector>

int main() {
  std::vector<int, std::allocator<int> > values;
  values.push_back(7);
  std::vector nested{1, 2, 3};
  return values[0] == 7 && nested[2] == 3 ? 0 : 1;
}
