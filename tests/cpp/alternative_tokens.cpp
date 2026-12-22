// The eleven *alternative tokens* ([lex.digraph]/2): each is a keyword to the
// lexer and the punctuator it stands for to every rule after it, so `and` is
// `&&`, `or` is `||`, `not` is `!`, `bitand`/`bitor`/`xor`/`compl` are the
// bitwise operators, `not_eq` is `!=`, and `and_eq`/`or_eq`/`xor_eq` are the
// compound assignments.  Each is exercised once in the place its punctuator
// would sit, including the condition of an `if`.
extern "C" int printf(const char*, ...);

int main() {
  int x = 1, y = 0;
  int both = x and y;
  int either = x or y;
  int negated = not y;
  int masked = x bitand 3;
  int merged = x bitor 2;
  int toggled = x xor 3;
  int inverted = compl x;
  int differs = x not_eq y;
  int and_assigned = x; and_assigned and_eq 3;
  int or_assigned = x; or_assigned or_eq 2;
  int xor_assigned = x; xor_assigned xor_eq 3;
  int guard = 0;
  if (not (x > 0 and y < 2)) guard = 1;
  printf("%d %d %d %d %d %d %d %d %d %d %d %d\n", both, either, negated, masked,
         merged, toggled, inverted, differs, and_assigned, or_assigned,
         xor_assigned, guard);
  return 0;
}
