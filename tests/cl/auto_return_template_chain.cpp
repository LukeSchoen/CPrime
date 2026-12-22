float sqrtf(float);

template <typename T>
struct Helper {
  static auto Map(const T &value)
  {
    return sqrtf((float)value);
  }
};

template <typename T>
auto Sqrt(const T &value)
{
  return Helper<T>::Map(value);
}

int main()
{
  float result = Sqrt(4.0f);
  return result == 2.0f ? 0 : 1;
}
