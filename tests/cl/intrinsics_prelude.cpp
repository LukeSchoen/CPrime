#include <immintrin.h>

int main() {
  unsigned long bit = 0;
  unsigned char found = _BitScanForward64(&bit, 1ull << 5);
  __m128i lanes = _mm_setr_epi16(0, 1, 2, 3, 4, 5, 6, 7);
  __m128i splat = _mm_set1_epi32(512);
  (void)lanes;
  (void)splat;
  if (!found || bit != 5) return 1;
  return 0;
}
