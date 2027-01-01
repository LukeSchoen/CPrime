// EXPECT_COMPILE_ARGS: -std=c++17
// Microsoft x64 passes a by-value record larger than eight bytes through a
// pointer to the caller's argument area, and that area is only sixteen-byte
// aligned because its address is a fixed rbp offset.  A parameter whose
// alignment is larger must therefore be copied into the callee's own aligned
// storage: its address cannot depend on the caller's frame, and its value has
// to survive the copy.  A parameter's own alignas must parse and give the
// parameter object that alignment too.
#include <cstdint>

namespace {

struct alignas(64) Cache { char data[64]; };
struct alignas(32) Wide { std::uint32_t value; };

int by_value(Cache passed) {
  if ((std::uintptr_t)&passed % 64) return 1;
  return passed.data[63] == 7 ? 0 : 2;
}

/* Callers with different frames: the caller's argument area is a fixed rbp
   offset, so without the callee's own storage at least one of these lands off
   the sixty-four-byte boundary. */
int pass16(Cache c) {
  volatile char pad[16];
  pad[0] = 1;
  return pad[0] ? by_value(c) : 0;
}
int pass40(Cache c) {
  volatile char pad[40];
  pad[0] = 1;
  return pad[0] ? pass16(c) : 0;
}
int pass72(Cache c) {
  volatile char pad[72];
  pad[0] = 1;
  return pad[0] ? pass40(c) : 0;
}

int wide_by_value(Wide w) {
  if ((std::uintptr_t)&w % 32) return 3;
  return w.value == 11 ? 0 : 4;
}

int scalar(alignas(64) std::uint32_t value) {
  if ((std::uintptr_t)&value % 64) return 5;
  return value == 13 ? 0 : 6;
}

}  // namespace

int main() {
  Cache cache;
  cache.data[63] = 7;
  int r = pass72(cache);
  if (r) return r;

  Wide wide;
  wide.value = 11;
  r = wide_by_value(wide);
  if (r) return r;

  return scalar(13);
}
