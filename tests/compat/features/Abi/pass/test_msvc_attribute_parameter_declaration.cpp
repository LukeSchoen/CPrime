// EXPECT_COMPILE_ARGS: -std=c++17
// A parameter declaration may begin with an attribute-specifier.  A *leading*
// `__attribute__((...))` group is a declaration specifier, so the parenthesized
// list is a parameter list and not a direct initializer; the same group in a
// non-leading position already parsed.  An `aligned` attribute on a parameter
// gives the parameter object that alignment in the callee, exactly as a
// parameter's own `alignas` does, because the caller's argument area is only
// sixteen-byte aligned.
#include <cstdint>

namespace {

int leading(__attribute__((unused)) int value) { return value == 3 ? 0 : 1; }

int nonleading(int pad, __attribute__((unused)) int value) {
  return pad == 1 && value == 3 ? 0 : 2;
}

/* The group in a parameter declaration as well as in the definition. */
int declared(__attribute__((unused)) int value);
int declared(__attribute__((unused)) int value) { return value == 5 ? 0 : 3; }

int aligned_leading(__attribute__((aligned(64))) int value) {
  if ((std::uintptr_t)&value % 64) return 4;
  return value == 7 ? 0 : 5;
}

int aligned_nonleading(int pad, __attribute__((aligned(64))) int value) {
  (void)pad;
  if ((std::uintptr_t)&value % 64) return 6;
  return value == 9 ? 0 : 7;
}

/* The same lookahead carries an `alignas` group in the non-leading position. */
int alignas_nonleading(int pad, alignas(64) int value) {
  (void)pad;
  if ((std::uintptr_t)&value % 64) return 10;
  return value == 13 ? 0 : 11;
}

struct alignas(64) Cache { char data[64]; };

/* A leading group on a by-value record whose type is itself over-aligned. */
int record(__attribute__((unused)) Cache passed) {
  if ((std::uintptr_t)&passed % 64) return 8;
  return passed.data[0] == 11 ? 0 : 9;
}

}  // namespace

int main() {
  Cache cache;
  cache.data[0] = 11;
  int r;
  r = leading(3); if (r) return r;
  r = nonleading(1, 3); if (r) return r;
  r = declared(5); if (r) return r;
  r = aligned_leading(7); if (r) return r;
  r = aligned_nonleading(1, 9); if (r) return r;
  r = alignas_nonleading(1, 13); if (r) return r;
  r = record(cache); if (r) return r;
  return 0;
}
