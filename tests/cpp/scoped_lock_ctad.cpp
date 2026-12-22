// Class-template argument deduction from a constructor call selects both
// scoped_lock mutex types before direct-initialization.
#include <mutex>

static int locks;
static int unlocks;
struct Lockable {
  void lock() { ++locks; }
  void unlock() { ++unlocks; }
};

int main() {
  Lockable first;
  Lockable second;
  Lockable third;
  {
    std::scoped_lock lock(first);
    if (locks != 1 || unlocks != 0) return 1;
  }
  {
    std::scoped_lock lock(first, second);
    if (locks != 3 || unlocks != 1) return 2;
  }
  {
    std::scoped_lock lock(first, second, third);
    if (locks != 6 || unlocks != 3) return 3;
  }
  std::scoped_lock source(first, second);
  std::scoped_lock target(static_cast<std::scoped_lock&&>(source));
  if (locks != 8 || unlocks != 6) return 4;
  return locks == 8 && unlocks == 6 ? 0 : 5;
}
