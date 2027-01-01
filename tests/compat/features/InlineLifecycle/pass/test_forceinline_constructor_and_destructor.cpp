// EXPECT_EXIT: 0
// `__forceinline` is an inline function specifier, so it may prefix an
// in-class lifecycle member exactly as `inline` does.  The lifecycle and
// constructor probes only recognized inline/__inline/__inline__, so
// `__forceinline Name()` fell through to the ordinary member parser, which
// read the injected class name as a type and reported `identifier expected`
// (the shape bullet3's `btVector3()` uses).
int ctor_count;
int dtor_count;

struct Box
{
  int value;

  __forceinline Box() : value(7) { ctor_count += 1; }
  __forceinline Box(int v) : value(v) { ctor_count += 1; }
  __forceinline ~Box() { dtor_count += value; }
  __forceinline int get() const { return value; }
};

int main()
{
  {
    Box box;
    if (box.get() != 7)
      return 1;
  }
  {
    Box box(3);
    if (box.get() != 3)
      return 2;
  }
  if (ctor_count != 2)
    return 3;
  if (dtor_count != 10)
    return 4;
  return 0;
}
