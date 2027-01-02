// std::current_exception() returns a handle to the caught object, and
// std::rethrow_exception publishes that handle again for a matching handler.
// The record return and by-value argument use the normal compiler ABI.
#include <exception>

struct Failure {
  int value;
  Failure(int v) : value(v) {}
};

int main() {
  std::exception_ptr empty;
  if (empty || std::current_exception()) return 1;
  try {
    throw Failure(37);
  } catch (...) {
    std::exception_ptr held = std::current_exception();
    if (!held) return 2;
    try {
      std::rethrow_exception(held);
    } catch (const Failure& error) {
      if (error.value != 37) return 3;
    }
    return 0;
  }
}
