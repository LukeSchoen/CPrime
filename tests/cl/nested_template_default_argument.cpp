template <typename T>
T Zero();

template <typename T>
struct Pair {
  T value;
};

template <typename T>
struct Value {
  Value(const Pair<T> &pair, const T &fallback = Zero<T>());
  T data;
};

int main()
{
  Pair<int> pair = {7};
  Value<int> value(pair);
  return value.data == 7 ? 0 : 1;
}
