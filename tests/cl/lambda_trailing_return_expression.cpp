// A lambda's explicit trailing return type is its call operator's return type
// before the body is emitted, so it can be used in an enclosing expression.
struct Text {
  int value;
  Text(int v = 0) : value(v) {}
};

Text operator+(const char *, const Text &right)
{
  return right;
}

int main()
{
  auto value = [](int x) -> Text
  {
    Text result;
    result.value = x;
    return result;
  };
  Text combined = "prefix" + value(3);
  return combined.value == 3 ? 0 : 1;
}
