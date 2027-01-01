#include <tuple>

int main() {
  int value = 0;
  std::tuple<int&> alias = std::tie(value);
  std::get<0>(alias) = 9;
  return value != 9;
}
