#include <algorithm>

struct Item
{
  int value;
  bool operator<(const Item &other) { return value < other.value; }
};

int main()
{
  Item items[2] = {{2}, {1}};
  std::sort(items, items + 2);
  return items[0].value == 1 ? 0 : 1;
}
