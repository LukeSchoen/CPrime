// A function-local static initializer_list keeps its backing array for the
// program, retries after a throwing element constructor, and destroys the
// completed elements at finalization.
#include <cstdlib>
#include <initializer_list>

int live;
int destroyed;
bool fail = true;

struct Item {
  int value;
  Item(int value) : value(value) {
    if (value == 8 && fail) throw value;
    ++live;
  }
  ~Item() {
    --live;
    destroyed = destroyed * 10 + value;
  }
};

struct FinalCheck {
  ~FinalCheck() {
    if (live || destroyed != 78721) std::abort();
  }
} final_check;

std::initializer_list<Item> globals = {1, 2};

const std::initializer_list<Item>& values() {
  static std::initializer_list<Item> result = {7, 8};
  return result;
}

int main() {
  if (live != 2 || globals.size() != 2) return 1;
  try {
    values();
    return 2;
  } catch (int value) {
    if (value != 8 || live != 2 || destroyed != 7) return 3;
  }
  fail = false;
  const Item* first = values().begin();
  if (live != 4 || first[0].value != 7 || first[1].value != 8) return 4;
  return values().begin() == first ? 0 : 5;
}
