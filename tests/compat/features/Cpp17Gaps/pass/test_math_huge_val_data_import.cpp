// EXPECT_COMPILE_ARGS: -std=c++17
// <math.h> spells HUGE_VAL through the legacy CRT data import `_imp___HUGE`.
// The packaged UCRT definition file does not carry `_HUGE`, so the link used
// to fail with "undefined symbol '_imp___HUGE'" while every function import
// from the same headers resolved.

#include <math.h>

int main()
{
  double value = HUGE_VAL;
  float wide = HUGE_VALF;
  long double widest = HUGE_VALL;
  return value > 1.0e300 && wide > 1.0e30f && widest > 1.0e300L
         && -HUGE_VAL < -1.0e300 ? 0 : 1;
}
