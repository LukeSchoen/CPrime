// EXPECT_EXIT: 0
/* A conditional expression is a constant expression when its condition is a
   named constant and each arm is one: `flag ? a : b` has to yield the chosen
   named `constexpr` constant even when neither arm is used anywhere else, so a
   static assertion on the join reads a value and not a leftover register.  The
   reported shape is two named `constexpr double` arms with a named `bool`
   condition; the `int` condition keeps the join independent of its type. */

constexpr double a = 1.5, b = 2.5;
constexpr bool flag = true;

static_assert((flag ? a : b) > 1.0, "named bool condition");
static_assert((flag ? a : b) < 2.0, "the true branch selects a");

constexpr bool other = false;
static_assert((other ? a : b) > 2.0, "the false branch selects b");

constexpr int small = 2, big = 5;
static_assert((other ? small : big) == 5, "int condition");

int main() { return 0; }
