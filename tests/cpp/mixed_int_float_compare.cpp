// Mixed integer/floating comparisons use the usual arithmetic conversions:
// both operands are compared after conversion to the floating type.  Cprime
// previously converted the right-hand floating value in XMM0, then overwrote
// it while converting the left integer into the same XMM0, so `1 > 0.00001`
// became `1.0 > 1.0` and answered false.
extern "C" int printf(const char*, ...);

int main()
{
  int one = 1;
  int zero = 0;
  int neg = -2;
  float fsmall = 0.00001f;
  double dsmall = 0.00001;
  double fone = 1.0;

  printf("%d\n", one > 0.00001);
  printf("%d\n", one > 0.00001f);
  printf("%d\n", one > dsmall);
  printf("%d\n", one > fsmall);
  printf("%d\n", one < 1.5);
  printf("%d\n", one == fone);
  printf("%d\n", one != fone);
  printf("%d\n", one <= 1.0);
  printf("%d\n", one >= 1.0);
  printf("%d\n", neg < 0.5);
  printf("%d\n", zero < dsmall);
  printf("%d\n", dsmall < one);
  printf("%d\n", fsmall < one);
  printf("%d\n", fone > one);
  return 0;
}
