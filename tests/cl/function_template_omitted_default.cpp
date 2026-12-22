// A function template may be called with a trailing parameter omitted when
// the declaration supplies its default; deduction sees only supplied values.
template <typename T>
T AddDefault(T value, T extra = 2)
{
  return T(value + extra);
}

int main()
{
  return AddDefault(40) == 42 ? 0 : 1;
}
