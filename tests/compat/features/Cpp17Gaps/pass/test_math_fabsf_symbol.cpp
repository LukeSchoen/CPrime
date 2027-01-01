// EXPECT_COMPILE_ARGS: -std=c++17
// <math.h> declares fabsf like its fourteen float siblings, but a call with a
// runtime argument links only when the float math symbols are actually
// exported: this used to fail with "undefined symbol 'fabsf'" while
// cosf/sinf/sqrtf and friends resolved.

#include <math.h>

float magnitude(float value)
{
  return fabsf(value);
}

int main()
{
  float negative = -2.5f;
  float positive = 3.5f;
  return magnitude(negative) == 2.5f
         && magnitude(positive) == 3.5f ? 0 : 1;
}
