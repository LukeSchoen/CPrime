/* A lambda's call operator is lowered once the enclosing function's scope is
   gone, so a name that only that scope declared must survive under the
   closure's class-lexical alias, exactly as a function-local class's member
   bodies already resolve it: a function-local typedef and a function-local
   class type are both usable from a lambda body.  A namespace-scope typedef
   keeps resolving the ordinary way. */
typedef unsigned long long global_bits_t;

int main()
{
  typedef unsigned long long bitmask_t;
  struct Local { int v; };

  auto to_bitmask = [](int idx) { return (bitmask_t)1 << idx; };
  auto make_local = []() { Local item; item.v = 5; return item.v; };
  auto from_global = []() { return (global_bits_t)7; };

  if (to_bitmask(2) != 4) return 1;
  if (make_local() != 5) return 2;
  if (from_global() != 7) return 3;
  return 0;
}
