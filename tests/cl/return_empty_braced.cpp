struct Result {
  Result() : value(0) {}
  int value;
};

Result Empty()
{
  return {};
}

template <typename T>
struct Box {
  Box() : value(0) {}
  T value;
};

Box<int> EmptyBox()
{
  return {};
}

int main()
{
  return Empty().value + EmptyBox().value;
}
