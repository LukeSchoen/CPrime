/* A declaration whose direct initializer is a functional cast built from
   ordinary names - `Box box(Point(x, y))` - was read as a function
   declaration because the comma inside `Point(x, y)` sits at paren depth one
   and its operands are names, so nothing marked the list as an expression.
   The list is a functional cast: a parenthesized declarator holds exactly one
   declarator and never a top-level comma, and `x`/`y` cannot begin a
   parameter declaration.  A function-type parameter `T (U, V)` is the one
   case where such a comma is a parameter separator, so it must stay a
   declaration. */
// EXPECT_EXIT: 0
#include <cstdint>

namespace {

struct Point
{
  std::int32_t x, y;
  Point(std::int32_t a, std::int32_t b) : x(a), y(b) {}
};

struct Box
{
  Point min, max;
  Box(Point v) : min(v), max(v) {}
};

/* `(int, int)` here is a parameter-declaration-list, so this stays a
   declaration and is not mistaken for an initializer. */
void takes_function(int (int, int));
void takes_function_pointer(int (*)(int, int));

}  // namespace

int main()
{
  std::int32_t x = 2, y = 5;
  Box box(Point(x, y));
  if (box.min.x != 2 || box.max.y != 5) return 1;
  return 0;
}
