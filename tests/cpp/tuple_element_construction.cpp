#include <tuple>

int main() {
  std::tuple<int, int> pair(1, 2);
  std::tuple<int, int, int> triple(3, 4, 5);
  return std::get<0>(pair) == 1 && std::get<1>(pair) == 2
         && std::get<2>(triple) == 5 ? 0 : 1;
}
