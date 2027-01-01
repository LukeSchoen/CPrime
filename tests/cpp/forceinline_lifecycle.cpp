int constructions;
int destroyed;

struct Box {
  int value;
  __forceinline Box() : value(4) { ++constructions; }
  __forceinline Box(int v) : value(v) { ++constructions; }
  __forceinline ~Box() { destroyed += value; }
};

int main() {
  {
    Box first;
    if (first.value != 4) return 1;
  }
  {
    Box second(6);
    if (second.value != 6) return 2;
  }
  return constructions != 2 || destroyed != 10;
}
