template <class T>
T clMin(T value)
{
  return value;
}

template <class T, class... Rest>
T clMin(T first, Rest... rest)
{
  T tail = clMin(rest...);
  return first < tail ? first : tail;
}

template <class T>
T clMax(T value)
{
  return value;
}

template <class T, class... Rest>
T clMax(T first, Rest... rest)
{
  T tail = clMax(rest...);
  return first > tail ? first : tail;
}

int main() {
  int lo = clMin(3, 1, 2);
  int hi = clMax(3, 1, 2);
  float flo = clMin(3.0f, 1.0f, 2.0f);
  float fhi = clMax(3.0f, 1.0f, 2.0f);
  return (lo == 1 && hi == 3 && flo == 1.0f && fhi == 3.0f) ? 0 : 1;
}
