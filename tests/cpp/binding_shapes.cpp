// The declaration shapes a large translation unit is written in: an unsized
// array takes its bound from its initializer (global and local, of ints and of
// records), a function-local `static` with a braced initializer is written into
// the image, an array parameter is a pointer, and a function may have more than
// sixteen parameters.
extern "C" int printf(const char*, ...);

struct Pair { int a, b; };

static const int g_ints[] = {1, 2, 3};
static const Pair g_pairs[] = {{1, 2}, {3, 4}, {5, 6}};
static const char* g_names[] = {"alpha", "beta"};

static int sum_array(int a[]) { return a[0] + a[1]; }
static int sum_bounded(int a[2]) { return a[0] * 10 + a[1]; }

// Seventeen parameters: the compiler's own call emitter has that many, and the
// parameter-name table used to hold sixteen.
static int many(int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8,
                int a9, int a10, int a11, int a12, int a13, int a14, int a15,
                int a16, int a17) {
  return a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10 + a11 + a12 + a13
         + a14 + a15 + a16 + a17;
}

int main() {
  int local[] = {7, 8};
  static int stat_ints[] = {10, 20, 30};
  static Pair stat_pairs[] = {{100, 200}, {300, 400}};
  static const char stat_str[] = "static";
  printf("%d %d %d\n", g_ints[2], g_pairs[1].b, sum_array(local));
  printf("%d %d\n", sum_bounded(local), g_names[1][0]);
  printf("%d %d %s\n", stat_ints[1], stat_pairs[1].a, stat_str);
  printf("%d\n", many(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17));
  return 0;
}
