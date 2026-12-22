// The integer SSE2 intrinsics used by the shipped image decoder must agree with
// native SSE2 in both width and lane semantics.
#include <immintrin.h>
extern "C" int printf(const char *, ...);

static unsigned long long h16(__m128i v) {
  unsigned char p[16];
  _mm_storeu_si128((__m128i *)p, v);
  unsigned long long h = 1469598103934665603ull;
  for (int i = 0; i < 16; i++) {
    h ^= p[i];
    h *= 1099511628211ull;
  }
  return h;
}

int main() {
  unsigned char aa[16], bb[16];
  for (int i = 0; i < 16; i++) {
    aa[i] = (unsigned char)(i * 17 + 3);
    bb[i] = (unsigned char)(250 - i * 11);
  }
  __m128i a = _mm_loadu_si128((const __m128i *)aa);
  __m128i b = _mm_loadu_si128((const __m128i *)bb);
  __m128i z = _mm_setzero_si128();
  printf("size %llu\n", (unsigned long long)sizeof(__m128i));
  printf("add32 %llu\n", h16(_mm_add_epi32(a, b)));
  printf("sub32 %llu\n", h16(_mm_sub_epi32(a, b)));
  printf("add16 %llu\n", h16(_mm_add_epi16(a, b)));
  printf("sub16 %llu\n", h16(_mm_sub_epi16(a, b)));
  printf("madd %llu\n", h16(_mm_madd_epi16(a, b)));
  printf("mulhi %llu\n", h16(_mm_mulhi_epi16(a, b)));
  printf("packs %llu\n", h16(_mm_packs_epi32(a, b)));
  printf("packus %llu\n", h16(_mm_packus_epi16(a, b)));
  printf("xor %llu\n", h16(_mm_xor_si128(a, b)));
  printf("set1_32 %llu\n", h16(_mm_set1_epi32(-1234567)));
  printf("set1_16 %llu\n", h16(_mm_set1_epi16((short)-1234)));
  printf("set1_8 %llu\n", h16(_mm_set1_epi8((char)-113)));
  printf("setr16 %llu\n", h16(_mm_setr_epi16(1, -2, 3, -4, 5, -6, 7, -8)));
  printf("shuf %llu\n", h16(_mm_shuffle_epi32(a, 0x4e)));
  printf("ins %llu\n", h16(_mm_insert_epi16(a, -123, 3)));
  printf("slldq %llu\n", h16(_mm_slli_si128(a, 5)));
  printf("srldq %llu\n", h16(_mm_srli_si128(a, 5)));
  printf("slld32 %llu\n", h16(_mm_slli_epi32(a, 7)));
  printf("srld32 %llu\n", h16(_mm_srli_epi32(a, 7)));
  printf("srad32 %llu\n", h16(_mm_srai_epi32(a, 7)));
  printf("slld16 %llu\n", h16(_mm_slli_epi16(a, 5)));
  printf("srld16 %llu\n", h16(_mm_srli_epi16(a, 5)));
  printf("srad16 %llu\n", h16(_mm_srai_epi16(a, 5)));
  printf("unpclb %llu\n", h16(_mm_unpacklo_epi8(a, b)));
  printf("unpchb %llu\n", h16(_mm_unpackhi_epi8(a, b)));
  printf("unpclw %llu\n", h16(_mm_unpacklo_epi16(a, b)));
  printf("unpchw %llu\n", h16(_mm_unpackhi_epi16(a, b)));
  printf("loadl %llu\n", h16(_mm_loadl_epi64((const __m128i *)aa)));
  unsigned char sl[16], su[16];
  for (int i = 0; i < 16; i++) sl[i] = su[i] = 0;
  _mm_storel_epi64((__m128i *)sl, a);
  _mm_storeu_si128((__m128i *)su, b);
  printf("storel %llu storeu %llu\n",
         h16(_mm_loadu_si128((const __m128i *)sl)),
         h16(_mm_loadu_si128((const __m128i *)su)));
  printf("zero %llu\n", h16(z));
  return 0;
}
