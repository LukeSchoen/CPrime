#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string.h>
#include <type_traits>

static_assert(std::is_same<decltype(std::abs(-1)), int>::value, "int abs");
static_assert(std::is_same<decltype(std::abs(-1L)), long>::value, "long abs");
static_assert(std::is_same<decltype(std::abs(-1LL)), long long>::value, "long long abs");
static_assert(std::is_same<decltype(std::abs(-0.5f)), float>::value, "float abs");
static_assert(std::is_same<decltype(std::abs(-0.5)), double>::value, "double abs");
static_assert(std::is_same<decltype(std::abs(-0.5L)), long double>::value, "long double abs");
static_assert(std::is_same<decltype(std::fabs(-0.5f)), float>::value, "float fabs");
static_assert(std::is_same<decltype(std::fabs(-3)), double>::value, "integer fabs");
static_assert(std::is_same<decltype(std::fabs(-0.5L)), long double>::value, "long double fabs");
static_assert(std::is_integral<const int>::value, "cv integral");
static_assert(std::is_integral<volatile unsigned long long>::value, "cb integral");
static_assert(std::is_floating_point<const volatile double>::value, "cv float");
static_assert(std::is_same<decltype(UINT32_C(1)), unsigned int>::value, "UINT32_C type");
static_assert(std::is_same<decltype(UINT64_C(1)), unsigned long long>::value, "UINT64_C type");

static unsigned long long bits_of(double value) {
  unsigned long long bits;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

int main() {
  if (std::abs(-3L) != 3L || std::abs(-5000000000LL) != 5000000000LL) return 1;
  if (std::abs(-0.5f) != 0.5f || std::abs(-0.25) != 0.25) return 2;
  if (std::fabs(-3) != 3.0 || std::fabs(-5000000000LL) != 5000000000.0) return 3;
  const unsigned long long mask = UINT64_C(0x7fffffffffffffff);
  if (bits_of(std::fabs(-0.0)) != 0) return 4;
  if (bits_of(std::abs(-0.0)) != 0) return 5;
  double negative_nan;
  const unsigned long long nan_bits = UINT64_C(0xfff8123456789abc);
  memcpy(&negative_nan, &nan_bits, sizeof(negative_nan));
  if (bits_of(std::fabs(negative_nan)) != (nan_bits & mask)) return 6;
  if (bits_of(std::abs(negative_nan)) != (nan_bits & mask)) return 7;
  volatile long double negative_zero = -0.0L;
  if (std::abs(negative_zero) != 0.0L) return 8;
  if (std::fabs(-HUGE_VAL) != HUGE_VAL) return 9;
  return 0;
}
