// A captureless, non-generic lambda converts to a pointer to function.  This is
// the shape used for callbacks passed to C APIs and container algorithms.
typedef int (*Transform)(int);

int main()
{
  Transform increment = [](int value) { return value + 1; };
  Transform doubled = [](int value) { return value * 2; };
  return increment(6) == 7 && doubled(6) == 12 ? 0 : 1;
}
