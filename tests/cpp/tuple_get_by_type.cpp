#include <tuple>

int main() {
  std::tuple<int, double, char> value{1, 2.5, 'c'};
  std::get<double>(value) = 3.5;
  const std::tuple<int, double, char>& view = value;
  return std::get<1>(value) == 3.5 && std::get<double>(view) == 3.5 ? 0 : 1;
}
