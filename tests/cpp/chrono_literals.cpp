#include <chrono>

using namespace std::chrono_literals;

int main() {
  auto seconds_value = 5s;
  if (seconds_value.count() != 5) return 1;
  if ((500ms).count() != 500) return 2;
  if (seconds_value != std::chrono::seconds(5)) return 3;
  return std::chrono::duration_cast<std::chrono::milliseconds>(seconds_value).count() == 5000
         ? 0 : 4;
}
