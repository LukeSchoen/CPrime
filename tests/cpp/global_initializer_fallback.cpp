// A static initializer probe may write candidate bytes and relocations before
// discovering that the object needs its constructor to run.  When the probe
// falls back to dynamic initialization, both the bytes and relocations belong
// to the discarded candidate and must not become unresolved image references.
#include <initializer_list>

extern "C" int printf(const char*, ...);

struct Tag {
  enum { Value = 7 };
};

struct Accumulator {
  void* slot;
  int total;
  Accumulator() : slot(0), total(0) {}
  Accumulator(std::initializer_list<int> values) : slot(0), total(0) {
    for (int value : values) total += value;
  }
};

static Accumulator global_values = { Tag::Value, 3 };

int main() {
  printf("%d\n", global_values.total);
  return global_values.slot == 0 && global_values.total == 10 ? 0 : 1;
}
