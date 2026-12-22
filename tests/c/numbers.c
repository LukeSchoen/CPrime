// Integer widths and conversions, and the floating-point operations.
double average(double a, double b) { return (a + b) / 2.0; }
float scale(float v, int n) { return v * (float)n; }

int main() {
  char c = (char)200;
  unsigned char u = (unsigned char)200;
  short s = (short)40000;
  unsigned int ui = 4000000000u;
  long long ll = -9000000000LL;
  int total = 0;
  total += (int)c;
  total += (int)u;
  total += (int)s;
  total += (int)(ui / 1000000u);
  total += (int)(ll / 1000000000LL);

  double d = average(3.0, 8.0);
  total += (int)d;
  float f = scale(2.5f, 4);
  total += (int)f;
  total -= (int)(1.9 + 2.9);
  return total % 251;
}
