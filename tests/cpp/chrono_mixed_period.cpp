#include <chrono>

using namespace std::chrono;

static_assert(is_same<decltype(seconds(1) + milliseconds(2)), milliseconds>::value,
              "mixed duration arithmetic");

int main() {
  milliseconds sum = seconds(5) + milliseconds(500);
  milliseconds difference = seconds(5) - milliseconds(500);
  return sum.count() == 5500 && difference.count() == 4500 ? 0 : 1;
}
