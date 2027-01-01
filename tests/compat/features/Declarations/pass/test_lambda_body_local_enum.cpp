/* A lambda's call operator is lowered once the enclosing function's scope is
   gone, so a qualified use of a function-local enum from the body must still
   reach its enumerator through the closure's class-lexical alias, exactly as a
   local class body already does.  A scoped enum stores its enumerator under
   the qualified name, an unscoped one under the bare name. */
int main()
{
  enum class Scoped : int { RED = 3, BLUE = 7 };
  enum Plain { GREEN = 5, AMBER = 11 };

  auto scoped = []() { return (int)Scoped::BLUE; };
  auto plain = []() { return (int)Plain::AMBER; };
  auto mixed = []() { return (int)Scoped::RED + (int)Plain::GREEN; };

  if (scoped() != 7) return 1;
  if (plain() != 11) return 2;
  if (mixed() != 8) return 3;
  return 0;
}
