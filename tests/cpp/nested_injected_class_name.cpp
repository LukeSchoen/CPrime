// A nested class's injected-class-name is its own type inside a member body.
// `cprime_find` used to skip the class's own name and expect the tag in enclosing
// scope; that works for a top-level class, but not for `Outer::Unit`.
extern "C" int printf(const char*, ...);

struct Outer
{
  struct Unit
  {
    int value;
    Unit() { value = 0; }
    void Update(Outer *pWorld);
  };
};

void Outer::Unit::Update(Outer *pWorld)
{
  Unit *pClosestUnit = nullptr;
  if (pWorld) pClosestUnit = this;
  if (pClosestUnit) pClosestUnit->value = 7;
}

int main()
{
  Outer world;
  Outer::Unit unit;
  unit.Update(&world);
  printf("%d\n", unit.value);
  return 0;
}
