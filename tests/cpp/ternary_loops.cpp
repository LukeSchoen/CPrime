// A conditional expression in a `for` header, where the `:` of the `?:` must
// not read as a range-based `for`'s colon, and a function big enough to need
// more than 256 branch labels.  The label table was fixed at 256 entries, and a
// function past it silently reused the entry-point label - a wrong answer, not a
// diagnostic - so the size of this case is the point of it.
extern "C" int printf(const char*, ...);

static int pick(int flag, int a, int b) {
  int s = 0;
  for (int i = (flag > 0) ? 1 : 0; i < 4; i++) s += a;
  for (int i = 0; i < ((flag > 1) ? 2 : 3); i++) s += b;
  return s;
}

int main() {
  printf("%d %d %d\n", pick(1, 2, 3), pick(0, 2, 3), pick(2, 2, 3));
  return 0;
}
