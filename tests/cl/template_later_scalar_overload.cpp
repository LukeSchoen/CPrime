template <typename T>
struct Pair
{
  T x;
  T y;
};

template <typename T>
auto ScalarLater(const Pair<T> &value);

template <typename T>
auto ScalarLater(const Pair<T> &value)
{
  return ScalarLater(value.x) + ScalarLater(value.y);
}

template <typename T>
auto ScalarLater(const T &value)
{
  return value;
}

int main()
{
  Pair<int> pair = {2, 3};
  return ScalarLater(pair) == 5 ? 0 : 1;
}
