struct Outer
{
  struct Inner
  {
    int value;
  };

  struct State
  {
    Inner Get() const;
  };
};

Outer::Inner Outer::State::Get() const
{
  Inner value{7};
  return value;
}

int main()
{
  Outer::State state;
  return state.Get().value == 7 ? 0 : 1;
}
