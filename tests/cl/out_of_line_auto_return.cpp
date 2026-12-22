// CL gives clHashMap::begin/end an out-of-line `auto` return.  The call site
// needs the concrete pointer type while the class-template substitution is live.

template <class T>
struct Bag
{
  T data[2];

  auto begin();
  auto begin() const;
  auto end();
};

template <class T>
auto Bag<T>::begin()
{
  return data;
}

template <class T>
auto Bag<T>::begin() const
{
  return data;
}

template <class T>
auto Bag<T>::end()
{
  return data + 2;
}

int main()
{
  Bag<int> bag;
  bag.data[0] = 7;
  int *p = bag.begin();
  return *p == 7 && bag.end() - p == 2 ? 0 : 1;
}
