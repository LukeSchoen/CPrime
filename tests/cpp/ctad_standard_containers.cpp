#include <array>
#include <tuple>
#include <utility>

int main() {
  std::array values{1, 2, 3};
  std::pair pair{4, 5};
  std::tuple triple{6, 7, 8};
  return values[2] == 3 && pair.second == 5 && std::get<2>(triple) == 8 ? 0 : 1;
}
