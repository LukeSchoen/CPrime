#include <initializer_list>

template <typename T>
class List
{
public:
  List() {}
  List(const std::initializer_list<T> &values) : count(values.size()) {}

  void PushBack(const List &) {}
  void PushBack(const T &) {}

  unsigned long long count;
};

int main()
{
  List<int> items;
  items.PushBack(List<int>{ 1, 2, 3 });
  return 0;
}
