#include <vector>

struct Item
{
  Item(int value) : value(value) {}
  int value;
};

int main()
{
  std::vector<Item> items;
  items.emplace_back(7);
  return items.size() == 1 && items.back().value == 7 ? 0 : 1;
}
