// CPrime accepts the inline-definition order below.  Selecting clCeil(double)
// must see the primary function template after its helper specialization.
struct Consumer {
  int convert(double value) const
  {
    return (int)clCeil(value);
  }
};

template <typename T>
struct Box2 {
  T x;
  T y;
};

template <typename T>
auto clCeil(const Box2<T> &value);

template <typename T>
struct CeilHelper {
  static inline auto Map(const T &value)
  {
    return (float)value;
  }
};

template <>
struct CeilHelper<double> {
  static inline auto Map(const double &value)
  {
    return (double)value;
  }
};

template <typename T>
auto clCeil(const T &value)
{
  return CeilHelper<T>::Map(value);
}

template <typename T>
auto clCeil(const Box2<T> &value)
{
  return Box2<T>{clCeil(value.x), clCeil(value.y)};
}

int main()
{
  Consumer consumer;
  return consumer.convert(2.5) == 2 ? 0 : 1;
}
