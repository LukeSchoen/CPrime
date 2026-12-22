// The shipped <system_error> fence: construct the exception through its
// runtime_error base, throw it, and read both the carried code and message.
#include <system_error>
#include <cstdio>

int main() {
  try {
    throw std::system_error(
        std::make_error_code(std::errc::invalid_argument), "bad argument");
  } catch (const std::system_error& e) {
    std::printf("%d %s\n", e.code().value(), e.what());
  } catch (...) {
    return 1;
  }
  return 0;
}
