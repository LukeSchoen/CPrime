/* The Lists That Really Are Direct Initializers Must Keep That Reading: A
   Parenthesized Ordinary Name, A Product, A Bitwise-And, A Call And A
   Functional Cast Of Two Names All Initialize The Declared Object. */
// EXPECT_EXIT: 0

int plus(int v) { return v + 1; }

struct Point
{
  int x, y;
  Point(int a, int b) : x(a), y(b) {}
};

struct Box
{
  Point p;
  Box(Point q) : p(q) {}
};

int main()
{
  int a = 3, b = 4;
  int copied(a);
  int product(a * b);
  int masked(a & b);
  int called(plus(4));
  Box box(Point(a, b));
  return (copied - 3) + (product - 12) + masked + (called - 5) + (box.p.y - b);
}
