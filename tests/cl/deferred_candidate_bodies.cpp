// A losing overload candidate is not instantiated for its body.  In particular,
// neither an invalid trailing-pack body nor an invalid auto-return body may be
// parsed when a fixed overload wins the call.

static int fixed_calls;

template <class T>
struct MissingValue {
  static auto Get();
};

template <class T>
auto Zero()
{
  return MissingValue<T>::Get();
}

int PickFixed(int value)
{
  fixed_calls += value;
  return value;
}

template <class T, class... Args>
auto PickFixed(T first, Args... rest)
{
  (void)first;
  (void)Zero<Args...>();
  return MissingDependency(rest...);
}

struct Number {
  int value;
};

template <class T>
auto PickAuto(T value)
{
  return MissingReturnDependency(value);
}

Number PickAuto(const Number &value)
{
  return value;
}

int main()
{
  if (PickFixed(7) != 7 || fixed_calls != 7) return 1;
  Number number = {11};
  if (PickAuto(number).value != 11) return 2;
  return 0;
}
