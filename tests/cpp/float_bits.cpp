// The bit patterns a compiler needs for itself.  A floating literal becomes
// bytes by storing the value through a union and reading the integer member, so
// the union round trip *is* the mechanism behind every `2.5` in a program - and
// this file is the corpus case that says so, because a self-host that could not
// round-trip those bits would miscompile every floating constant silently.
extern "C" int printf(const char*, ...);

typedef unsigned long long u64;

static u64 double_bits(double d) {
  union { double d; u64 u; } x;
  x.d = d;
  return x.u;
}

static unsigned float_bits(float f) {
  union { float f; unsigned u; } x;
  x.f = f;
  return x.u;
}

// A parameter, a local and a literal are three different ways the value can
// arrive, and all three go through the same store.
static double from_int(int i) { return i; }          // a conversion, not a literal

int main() {
  double d = 2.5;
  float f = 1.5f;
  printf("%llx %llx\n", double_bits(d), double_bits(from_int(1)));
  printf("%x %x\n", float_bits(f), float_bits(1.0f));
  printf("%.1f %.1f %.1f\n", d, (double)f, from_int(3));
  return 0;
}
