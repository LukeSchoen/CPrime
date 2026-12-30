// The floating-point shapes the compiler's own source is written in, each of
// which was a wrong answer until the first self-host found it:
//
//   * a floating *condition* (`if (d)`, `d ? a : b`) is `d != 0`.  The test read
//     RAX - whatever integer the last address left there - so `if (0.0)` was
//     always true, and `cprime_read_double`'s `if (frac) break;` broke the loop on
//     the first fraction digit.
//   * `bool(0.5)` is true.  The value used to go through the *integer*
//     conversion, so anything between 0 and 1 truncated to zero.
//   * `x *= n` and `x /= y` convert the right side to the left side's type
//     before storing it.  `2.5 *= 10` stored an int and read the slot as a
//     double: 0, silently.
extern "C" int printf(const char*, ...);

static int truth_if(double d) { if (d) return 1; return 0; }
static int truth_q(double d) { return d ? 1 : 0; }
static int to_bool(double d) { return (int)(bool)d; }

static double mul_int(double f) { f *= 10; return f; }
static double div_dbl(double f, double g) { f /= g; return f; }
static double mul_dbl(double f, double g) { f *= g; return f; }
static double add_dbl(double f, double g) { f += g; return f; }

static float fmul_int(float f) { f *= 4; return f; }
static float fdiv_dbl(float f, double g) { f /= g; return f; }

int main() {
  printf("%d %d %d\n", truth_if(0.0), truth_if(2.5), truth_if(-0.0));
  printf("%d %d %d\n", truth_q(0.0), truth_q(2.5), to_bool(0.5));
  double t = 2.5, h = 2.0;
  printf("%.4f %.4f %.4f %.4f\n", mul_int(t), div_dbl(t, h), mul_dbl(t, h), add_dbl(t, h));
  float ft = 2.5f;
  printf("%.4f %.4f\n", (double)fmul_int(ft), (double)fdiv_dbl(ft, h));
  return 0;
}
