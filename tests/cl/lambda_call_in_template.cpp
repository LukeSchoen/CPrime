// A closure created in one function and called after template replay still
// retains its body location and lexical scope for auto return deduction.
template <typename Callable>
long invoke(Callable callable)
{
  return callable(20);
}

int main()
{
  auto add = [](int value)
  {
    return value + 22;
  };
  return invoke(add) == 42 ? 0 : 1;
}
