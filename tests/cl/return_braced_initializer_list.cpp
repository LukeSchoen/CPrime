#include <initializer_list>

template <typename T>
class List
{
public:
  List() {}
  List(const std::initializer_list<T> &) {}
};

struct Item
{
  Item() {}
  Item(int) {}
};

List<Item> Build()
{
  return { Item(1), Item(2) };
}

int main()
{
  List<Item> items = Build();
  (void)items;
  return 0;
}
