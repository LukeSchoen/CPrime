// A conditional whose arms are both lvalues of the same type is itself an
// lvalue, so it can be assigned to (`(c ? a : b) = v`) and bound by a reference.
extern "C" int printf(const char*, ...);

int ga = 1, gb = 2;

struct Pair { int lo, hi; };

const int& minimum(const int& a, const int& b) { return a < b ? a : b; }

int& choose(bool first, int& a, int& b) { return first ? a : b; }

int main() {
  bool c = true;
  (c ? ga : gb) = 9;
  printf("%d %d\n", ga, gb);
  Pair p; p.lo = 3; p.hi = 4;
  (c ? p.lo : p.hi) += 10;
  printf("%d %d\n", p.lo, p.hi);
  int arr[2] = {5, 6};
  int& r = c ? arr[0] : arr[1];
  r = 50;
  printf("%d %d\n", arr[0], arr[1]);
  if (&minimum(ga, gb) != &gb) return 1;
  choose(false, ga, gb) = 61;
  if (ga != 9 || gb != 61) return 2;
  if (&choose(true, ga, gb) != &ga) return 3;
  return 0;
}
