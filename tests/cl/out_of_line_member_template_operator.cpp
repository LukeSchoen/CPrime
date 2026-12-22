template <typename T>
struct Vector
{
  T x;

  template <typename U>
  Vector<T> &operator=(const Vector<U> &rhs);
  template <typename U>
  Vector<T> operator+(const Vector<U> &rhs) const;
  template <typename U>
  int value(const Vector<U> &rhs) const;
};

template <typename T>
template <typename U>
Vector<T> &Vector<T>::operator=(const Vector<U> &rhs)
{
  x = rhs.x;
  return *this;
}

template <typename T>
template <typename U>
Vector<T> Vector<T>::operator+(const Vector<U> &rhs) const
{
  return Vector<T>{x + rhs.x};
}

template <typename T>
template <typename U>
int Vector<T>::value(const Vector<U> &rhs) const
{
  return (int)(x + rhs.x);
}

int main()
{
  Vector<int> left = {0};
  Vector<int> right = {7};
  left = right;
  Vector<unsigned char> other = {9};
  left = other;
  Vector<int> sum = left + right;
  return left.x == 9 && sum.x == 16 && left.value(other) == 18 ? 0 : 1;
}
