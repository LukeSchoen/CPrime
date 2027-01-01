// EXPECT_COMPILE_ARGS: -std=c++17
// C++17 gap probe: a new-expression of a type whose alignment exceeds the
// default sixteen bytes must select the aligned allocation function
// operator new(size_t, std::align_val_t) and release the block with the
// matching operator delete(void*, std::align_val_t).  The replaced global
// operators count the calls, so a fall back to plain allocation is caught even
// when the returned address happens to be aligned; the addresses are checked
// too, and the array carries its cookie without disturbing the element
// alignment.
#include <cstdint>
#include <cstdlib>
#include <malloc.h>
#include <new>

namespace {

int aligned_new_calls = 0;
int aligned_delete_calls = 0;
int destroyed = 0;

struct alignas(64) Plain { char data[64]; };
struct alignas(32) Wide { std::uint32_t value; };

struct alignas(64) Guarded {
  std::uint32_t value;
  virtual int read() const { return (int)value; }
  ~Guarded() { ++destroyed; }
};

}  // namespace

void *operator new(std::size_t size, std::align_val_t alignment) {
  ++aligned_new_calls;
  void *pointer = _aligned_malloc(size ? size : 1, (std::size_t)alignment);
  if (!pointer) throw std::bad_alloc();
  return pointer;
}

void *operator new[](std::size_t size, std::align_val_t alignment) {
  ++aligned_new_calls;
  void *pointer = _aligned_malloc(size ? size : 1, (std::size_t)alignment);
  if (!pointer) throw std::bad_alloc();
  return pointer;
}

void operator delete(void *pointer, std::align_val_t) noexcept {
  ++aligned_delete_calls;
  _aligned_free(pointer);
}

void operator delete[](void *pointer, std::align_val_t) noexcept {
  ++aligned_delete_calls;
  _aligned_free(pointer);
}

int main() {
  Plain *plain = new Plain;
  if ((std::uintptr_t)plain % 64) return 1;
  if (aligned_new_calls != 1) return 2;
  plain->data[63] = 7;
  if (plain->data[63] != 7) return 3;
  delete plain;
  if (aligned_delete_calls != 1) return 4;

  Wide *wide = new Wide;
  if ((std::uintptr_t)wide % 32) return 5;
  if (aligned_new_calls != 2) return 6;
  delete wide;
  if (aligned_delete_calls != 2) return 7;

  Guarded *guarded = new Guarded;
  if ((std::uintptr_t)guarded % 64) return 8;
  guarded->value = 12;
  if (guarded->read() != 12) return 9;
  delete guarded;
  if (destroyed != 1) return 10;

  Plain *array = new Plain[3];
  if ((std::uintptr_t)array % 64) return 11;
  array[2].data[63] = 8;
  if (array[2].data[63] != 8) return 12;
  delete[] array;

  Guarded *guard_array = new Guarded[4];
  if ((std::uintptr_t)guard_array % 64) return 13;
  delete[] guard_array;
  if (destroyed != 5) return 14;

  if (aligned_new_calls != 5) return 15;
  if (aligned_delete_calls != 5) return 16;

  return 0;
}
