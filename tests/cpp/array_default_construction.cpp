// A local array of class objects default-initializes every element.  This
// includes a class-template specialization, the shape used by container arrays
// such as clJumpMap's `clList<clVec4I> fronts[2]`.
#include <cstdio>

static int constructed;

struct Slot {
  int value;

  Slot() : value(20 + constructed++) {}
};

template <class T>
struct Box {
  T value;

  Box() : value(30 + constructed++) {}
};

int main()
{
  Slot slots[2];
  Box<int> boxes[2];
  std::printf("%d %d %d %d\n", slots[0].value, slots[1].value,
              boxes[0].value, boxes[1].value);
  return constructed == 4 && slots[0].value == 20 && slots[1].value == 21
             && boxes[0].value == 32 && boxes[1].value == 33
         ? 0 : 1;
}
