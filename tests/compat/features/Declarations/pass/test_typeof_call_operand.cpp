/* The operand of a typeof-like specifier is a type-id or an expression, and a
   leading type name was enough to read it as a type-id: `clMove(value)`,
   which is `((__typeof__(value) &&)(value))`, therefore parsed
   `clMove(ClXml(object.Serialize(0, 0)))` as the function type returning
   ClXml and reported the constructor's first argument as the error ("')'
   expected (got 'o')").  cpc's own decltype reads the same operand as the
   expression it is: a group that cannot begin a parameter declaration is the
   expression, while a bare type name, a pointer to one and a function type
   keep their type-id readings. */
// EXPECT_EXIT: 0

template <class T>
struct Box
{
  Box(T value) : stored(value) {}
  Box(Box &&other) : stored(other.stored) {}
  T stored;
};

typedef Box<int> ClXml;

struct Wrapper
{
  ClXml Serialize(int, int) { return ClXml(0); }
};

#define clMove(value) ((__typeof__(value) &&)(value))

typedef __typeof__(ClXml) SameType;
typedef __typeof__(ClXml *) PointerType;
typedef __typeof__(ClXml(int)) FunctionType;

int main()
{
  Wrapper object;
  SameType moved = clMove(ClXml(object.Serialize(0, 0)));
  PointerType pointer = &moved;
  FunctionType *function = 0;
  (void)pointer;
  (void)function;
  return moved.stored;
}
