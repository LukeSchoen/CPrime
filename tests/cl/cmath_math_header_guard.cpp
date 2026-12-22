#define isnan(x) cpc_math_macro_must_be_undefed
#include <cmath>

#if !defined(_MATH_H_)
#error cmath must claim the C math header guard
#endif
#if defined(isnan)
#error cmath must replace the C math classification macros
#endif

int main() {
  float value = -3.5f;
  return fabsf(value) == 3.5f && !isnan(value) ? 0 : 1;
}
