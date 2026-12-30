// A braced record argument must have a defined value even when construction
// fails, so overload probing reports a diagnostic instead of reading CprimeVal's
// uninitialized type.

template <class T>
struct Pair
{
  T first;
  T second;
};

template <class T>
struct Items
{
  T values[2];
  int count;

  Items() : count(0) {}
  void push(T const &value);
};

template <class T>
void Items<T>::push(T const &value)
{
  values[count++] = value;
}

int main()
{
  Items<Pair<int> > items;
  items.push({4, 9});
  return items.count == 1 && items.values[0].second == 9 ? 0 : 1;
}
