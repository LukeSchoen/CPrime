// With one argument, the fixed overload is more specialized than the
// trailing-pack overload with an empty pack.  The pack body is not instantiated
// and must not turn its recursive zero-argument call into a diagnostic.

static int selected;

template <typename T>
int Pick(const T &value);

template <typename T, typename... Args>
int Pick(const T value, Args... args);

template <typename T>
int ForwardPick(const T &left, const T &right)
{
  return Pick(left, right);
}

template <typename T>
int RefPick(const T &value);

template <typename T, typename... Args>
int RefPick(const T &value, Args... args);

template <typename T>
int RefPick(const T &value)
{
  return value;
}

template <typename T, typename... Args>
int RefPick(const T &value, Args... args)
{
  (void)value;
  return RefPick(args...);
}

template <typename T>
int Pick(const T &value)
{
  selected = value;
  return value;
}

template <typename T, typename... Args>
int Pick(const T value, Args... args)
{
  (void)value;
  return Pick(args...);
}

int main()
{
  int result = Pick(17);
  if (result != 17 || selected != 17) return 1;
  result = Pick(17, 29);
  if (result != 29 || selected != 29) return 2;
  result = ForwardPick(31, 47);
  if (result != 47 || selected != 47) return 3;
  return RefPick(53, 71) == 71 ? 0 : 4;
}
