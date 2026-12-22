// Function templates: deduction, replay, and the instantiation cache.  Each
// distinct argument type is one body; the same call twice is the same body.
extern "C" int printf(const char*, ...);

template <class T>
T maxv(T a, T b) { return a > b ? a : b; }

template <typename T>
T twice(T v) { return v + v; }

template <class T>
T sum3(T a, T b, T c) { return a + b + c; }

template <class T>
T* pick(T* a, T* b, int which) { return which ? b : a; }

template <class T>
T clamp0(T v) { T zero = 0; return v < zero ? zero : v; }

struct Pt { int x, y; };

int main() {
  printf("%d %d %d\n", maxv(3, 7), twice(4), sum3(1, 2, 3));
  printf("%f %f\n", maxv(2.5, 1.5), twice(1.25));
  printf("%d %d\n", clamp0(-5), clamp0(9));
  int a = 11, b = 22;
  printf("%d %d\n", *pick(&a, &b, 0), *pick(&a, &b, 1));
  printf("%d\n", maxv(maxv(1, 2), maxv(3, 4)));
  return maxv(3, 7) + twice(4);
}
