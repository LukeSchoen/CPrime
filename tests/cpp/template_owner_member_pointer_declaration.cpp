template<class T>
struct Box {
  int value;
  int add(int amount) { return value + amount; }
};

struct Generic {
  int value;
  template<class T> int add(T amount) { return value + amount; }
};

int main() {
  Box<int> box;
  box.value = 7;
  int (Box<int>::*plain)(int) = &Box<int>::add;
  if ((box.*plain)(3) != 10) return 1;

  Generic generic;
  generic.value = 11;
  int (Generic::*templated)(int) = &Generic::add<int>;
  return (generic.*templated)(3) == 14 ? 0 : 2;
}
