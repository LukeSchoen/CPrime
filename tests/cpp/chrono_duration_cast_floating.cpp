#include <chrono>

int main() {
  using namespace std::chrono;
  return duration_cast<duration<double>>(milliseconds(1500)).count() == 1.5 ? 0 : 1;
}
