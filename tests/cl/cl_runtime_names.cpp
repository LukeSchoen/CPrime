#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <immintrin.h>

int main()
{
  char text[8];
  _snprintf(text, sizeof(text), "%d", CLOCKS_PER_SEC);
  char *path = getenv("PATH");
  __m128i lanes = _mm_set1_epi32(3);
  lanes = _mm_add_epi32(lanes, _mm_set1_epi32(4));
  if (!text[0] && path && ((int *)&lanes)[0] == 7) __debugbreak();
  return 0;
}
