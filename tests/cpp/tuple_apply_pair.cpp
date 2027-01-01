#include <tuple>
#include <utility>

int add(int left, int right) { return left + right; }

int main() {
  std::pair<int, int> arguments = std::make_pair(2, 3);
  return std::apply(add, arguments) == 5 ? 0 : 1;
}
