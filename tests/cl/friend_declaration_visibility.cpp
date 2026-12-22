// A non-defining friend declaration is a namespace-scope declaration visible
// to argument-dependent lookup while a template body is instantiated.
struct Item {
  int value;

  friend int ReadItem(const Item *item);
};

template <typename T>
int ReadThrough(T *value)
{
  return ReadItem(value);
}

int main()
{
  Item item = {7};
  return ReadThrough(&item);
}
