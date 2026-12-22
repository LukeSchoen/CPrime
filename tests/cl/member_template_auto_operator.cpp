template <typename T>
struct Vec {
  T x;

  template <typename U>
  auto operator-(const Vec<U> &other) const;
};

template <typename T>
auto Make(const T &value)
{
  return Vec<T>{value};
}

template <typename T>
template <typename U>
auto Vec<T>::operator-(const Vec<U> &other) const
{
  return Make(x - other.x);
}

template <typename T>
T SumComponents(const Vec<T> &value)
{
  return value.x;
}

int main()
{
  Vec<int> left = {7};
  Vec<int> right = {2};
  return SumComponents(left - right) == 5 ? 0 : 1;
}
