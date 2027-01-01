// C++14 digit separators are part of a pp-number, including between hexadecimal
// fraction digits, and the constant evaluator preserves their IEEE float type.
static_assert(1'234 == 1234);
static_assert(0xA'F == 175);
static_assert(0b10'01 == 9);
static_assert(01'23 == 83);
static_assert(1'2.3'4e1'0 == 123400000000.0);
static_assert(0x1'A.F'0p1'0 == 27584.0);
static_assert(.1'25 == 0.125);
static_assert(1.2'5e-0'1 == 0.125);
static_assert(0xA'Bp-0'1 == 85.5);

int main() {
  float narrow = 0x1'A.F'0p1'0f;
  double wide = 1'2.3'4e1'0;
  long double longest = 0xA'Bp-0'1L;
  if (narrow != 27584.0f) return 1;
  if (wide != 123400000000.0) return 2;
  if (longest != 85.5L) return 3;
  return 0;
}
