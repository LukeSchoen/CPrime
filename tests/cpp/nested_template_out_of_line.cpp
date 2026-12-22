// A nested template-id ending in `>>` can be both the return type of an
// out-of-line member definition and the spelling of a temporary.  The first
// `>` closes the nested argument and the second closes the outer list; neither
// may be mistaken for the start of the member's or temporary's parameter list.
#include <cstdio>

template <class T>
class List {
public:
  List() : value(0) {}
  List(T v) : value(v) {}
  T value;
};

template <class T>
class Vec {
public:
  Vec() : value(0) {}
  Vec(T v) : value(v) {}
  T value;
};

class Item {
public:
  List<Vec<int>> Get() const;
};

List<Vec<int>> Item::Get() const {
  return List<Vec<int>>(Vec<int>(7));
}

int main() {
  Item item;
  List<Vec<int>> result = item.Get();
  printf("%d\n", result.value.value);
  return result.value.value == 7 ? 0 : 1;
}
