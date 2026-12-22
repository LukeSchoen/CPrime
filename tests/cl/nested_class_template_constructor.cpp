template <typename T>
struct Outer
{
  struct Inner
  {
    Inner(T value);
    T value;
  };

  Inner Make(T value) { return Inner(value); }
};

template <typename T>
Outer<T>::Inner::Inner(T value)
  : value(value)
{
}

int main()
{
  Outer<int> outer;
  Outer<int>::Inner inner = outer.Make(7);
  return inner.value == 7 ? 0 : 1;
}
