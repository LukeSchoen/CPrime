/* The operand of a decltype/typeof/sizeof-like specifier is an expression,
   so a value or operator token inside it is no evidence that the surrounding
   parenthesized list is a direct initializer.  The declaration probe read
   such a token as an initializer operand, so a function declaration whose
   parameter type is `decltype(1)` (or `decltype(1 + 2)`) reported
   `declaration of void object`, while the file-scope object and the member
   function of the same type were accepted.  The operand's angle-free depth is
   also forgotten once its list closes, so a functional cast written after it
   (`W w(decltype(1)(3));`) is still read as the initializer it is. */
// EXPECT_EXIT: 0

struct W
{
  W(int) {}
};

decltype(1) file_scope_value;

void take(decltype(1) x);
void take(decltype(1) x) { (void)x; }

void take_sum(decltype(1 + 2) x);
void take_sum(decltype(1 + 2) x) { (void)x; }

int main()
{
  take(3);
  take_sum(4);
  file_scope_value = 5;
  W w(decltype(1)(3));
  (void)w;
  return file_scope_value - 5;
}
