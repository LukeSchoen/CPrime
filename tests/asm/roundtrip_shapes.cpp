// A broad executable corpus for mnemonic -S round-tripping.  It intentionally
// exercises scalar integer widths, division, shifts, floating conversions and
// arithmetic, packed SSE2, atomics, exceptions, large stack frames, member
// calls, and static data while checking the answer at run time.
#include <cstdio>
#include <emmintrin.h>

static volatile long long global_sink = 0x123456789abcdef0LL;

struct Scale {
  int factor;
  int apply(int value) const { return value * factor; }
};

static int switch_shape(int x) {
  switch (x & 7) {
    case 0: return 3;
    case 1: return 5;
    case 2: return 7;
    case 3: return 11;
    case 4: return 13;
    case 5: return 17;
    case 6: return 19;
    default: return 23;
  }
}

static long long integer_shape(long long a, unsigned b) {
  signed char sc = (signed char)a;
  unsigned short us = (unsigned short)b;
  long long r = a * 3 - (long long)sc + (long long)us;
  r ^= (r << 3) + (r >> 2);
  r += (long long)(b / 7u) + (long long)(b % 11u);
  return r;
}

static long long divide_shape(long long a, long long b) {
  return a / b;
}

static int vla_shape(int n) {
  int values[n] = {};
  values[n - 1] = 42;
  return values[n - 1];
}

static double float_shape(double x, float y) {
  float a = (float)x + y * 2.0f;
  double b = (double)a / 3.5;
  if (!(b > 0.0) || b != b) return -1.0;
  double c = b;
  c += 1.0;
  return c * 4.0 - (double)(long long)b;
}

static int vector_shape() {
  __m128i a = _mm_set1_epi32(7);
  __m128i b = _mm_set1_epi32(3);
  __m128i c = _mm_add_epi32(a, b);
  __m128i d = _mm_sub_epi32(c, _mm_set1_epi32(1));
  __m128i e = _mm_packs_epi32(d, a);
  __m128i f = _mm_packus_epi16(e, e);
  int lanes[4] = {0, 0, 0, 0};
  unsigned char bytes[16];
  _mm_storeu_si128((__m128i *)lanes, d);
  _mm_storeu_si128((__m128i *)bytes, f);
  return lanes[0] + lanes[1] + lanes[2] + lanes[3]
         + bytes[0] + bytes[15];
}

static int atomic_shape() {
  int value = 10;
  int expected = 10;
  int desired = 21;
  if (!__atomic_compare_exchange_n(&value, &expected, desired, 0,
                                   __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
    return 0;
  return __atomic_exchange_n(&value, 2, __ATOMIC_SEQ_CST) + value;
}

int main() {
  volatile char large_frame[6000];
  large_frame[0] = 1;
  large_frame[5999] = 2;

  long long iv = integer_shape(global_sink, 1001u);
  if (divide_shape(84, 2) != 42) return 9;
  if (vla_shape(8) != 42) return 10;
  if (switch_shape(7) != 23) return 1;
  if (float_shape(7.0, 2.0f) < 0.0) return 2;
  if (vector_shape() != 52) return 3;
  if (atomic_shape() != 23) return 4;
  try {
    Scale s{3};
    if (s.apply(14) != 42) return 5;
  } catch (...) {
    return 6;
  }
  if (large_frame[0] != 1 || large_frame[5999] != 2) return 7;
  if (iv == 0) return 8;
  std::printf("asm shapes 42\n");
  return 0;
}
