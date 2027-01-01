#include <chrono>

int main() {
  using namespace std::chrono;
  return floor<seconds>(milliseconds(1500)) == seconds(1)
         && ceil<seconds>(milliseconds(1500)) == seconds(2)
         && round<seconds>(milliseconds(1500)) == seconds(2)
         && duration<double>(milliseconds(1500)).count() > 1.4 ? 0 : 1;
}
