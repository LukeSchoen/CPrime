template <typename T>
struct Triple {
  T x, y, z;

  Triple(const T &a, const T &b, const T &c) : x(a), y(b), z(c) {}
  static Triple Zero();
};

template <typename T>
Triple<T> Triple<T>::Zero()
{
  return Triple<T>(0, 0, 0);
}

int main()
{
  Triple<int> value = Triple<int>::Zero();
  return value.x + value.y + value.z;
}
