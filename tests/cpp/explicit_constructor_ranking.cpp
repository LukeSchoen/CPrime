// An explicit constructor remains usable for direct initialization but is not
// an implicit conversion candidate in overload resolution.
struct Strict {
  int value;
  explicit Strict(int input) : value(input) {}
};

static int choose(Strict) { return 1; }
static int choose(long) { return 2; }

int main()
{
  Strict direct(12);
  return direct.value == 12 && choose(3) == 2 && choose(direct) == 1 ? 0 : 1;
}
