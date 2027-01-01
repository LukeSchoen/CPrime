// EXPECT_COMPILE_ARGS: -std=c++17
// C++17 gap probe: an automatic object whose alignment is larger than the
// sixteen-byte frame base.  Its address is formed at the declaration and kept
// in a slot, so a scalar, an array and a polymorphic class all land aligned.
#include <cstdint>

namespace {

struct alignas(64) Cache { char data[64]; };
struct alignas(32) Wide { std::uint32_t value; };

int destroyed = 0;

struct alignas(64) Guarded {
  std::uint32_t value;
  virtual int read() const { return (int)value; }
  ~Guarded() { ++destroyed; }
};

struct alignas(64) Owned { Guarded guarded; };

}  // namespace

int main() {
  alignas(64) int scalar = 5;
  if ((std::uintptr_t)&scalar % 64) return 1;
  if (scalar != 5) return 2;
  scalar = 6;
  if (scalar != 6) return 3;

  Cache cache;
  if ((std::uintptr_t)&cache % 64) return 4;
  cache.data[63] = 7;
  if (cache.data[63] != 7) return 5;

  alignas(32) char buffer[40];
  if ((std::uintptr_t)buffer % 32) return 6;
  char *decayed = buffer;
  if (decayed != reinterpret_cast<char *>(&buffer)) return 7;
  buffer[39] = 8;
  if (decayed[39] != 8) return 8;

  Wide wide;
  if ((std::uintptr_t)&wide % 32) return 9;
  wide.value = 10;
  if (wide.value != 10) return 10;

  {
    Guarded guarded;
    if ((std::uintptr_t)&guarded % 64) return 11;
    guarded.value = 12;
    if (guarded.read() != 12) return 12;
  }
  if (destroyed != 1) return 13;

  {
    Owned owned;
    if ((std::uintptr_t)&owned % 64) return 14;
    if ((std::uintptr_t)&owned.guarded % 64) return 15;
    owned.guarded.value = 16;
    if (owned.guarded.read() != 16) return 17;
    if (destroyed != 1) return 18;
  }
  if (destroyed != 2) return 19;
  return 0;
}
