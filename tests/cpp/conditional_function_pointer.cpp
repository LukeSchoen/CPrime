// Function designators decay to pointers before the conditional operator picks
// its result type, including when the two operands name different functions.
static int add_two(int value) { return value + 2; }
static int times_three(int value) { return value * 3; }

int main()
{
  int (*select_true)(int) = true ? add_two : times_three;
  int (*select_false)(int) = false ? add_two : times_three;
  return select_true(5) == 7 && select_false(5) == 15 ? 0 : 1;
}
