struct State
{
  State(unsigned id, bool useDefault) : id(id), useDefault(useDefault) {}
  unsigned id;
  bool useDefault;
};

int Value()
{
  static State global((unsigned)1, true);
  return global.id;
}

int main()
{
  return Value() == 1 ? 0 : 1;
}
