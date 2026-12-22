// Defaults belong to the in-class declaration.  The out-of-line definition
// installs parameter names and its body, but must keep those defaults.
struct Dump {
  Dump(const int &value, long first = 1, long second = 2);
  int value;
};

Dump::Dump(const int &input, long, long)
  : value(input)
{
}

int main()
{
  Dump dump(7);
  return dump.value == 7 ? 0 : 1;
}
