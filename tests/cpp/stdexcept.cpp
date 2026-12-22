// The shipped <stdexcept>: each class keeps the message it was built with - from
// a `const char*` and from a `std::string` - so a temporary survives the throw
// and reads back in the handler, which is the shape boost::date_time's
// `bad_weekday` derives from.
#include <stdexcept>
#include <string>
extern "C" int printf(const char*, ...);

struct BadWeekday : std::out_of_range {
  BadWeekday() : std::out_of_range("bad weekday") {}
};

int main() {
  std::out_of_range range(std::string("weekday is out of range 0..6"));
  std::length_error length("too long");
  std::runtime_error late(std::string("late"));
  printf("%d %d %d\n", (int)(std::string(range.what()) == "weekday is out of range 0..6"),
         (int)(std::string(length.what()) == "too long"),
         (int)(std::string(late.what()) == "late"));

  try {
    throw BadWeekday();
  } catch (const std::out_of_range& e) {
    printf("derived %s\n", e.what());
  }

  try {
    throw std::runtime_error("thrown");
  } catch (const std::exception& e) {
    printf("base %s\n", e.what());
  }
  return 0;
}
