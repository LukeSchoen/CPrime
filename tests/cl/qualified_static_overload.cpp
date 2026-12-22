// A qualified class call must select from the complete static/non-static
// overload family without turning the static arm into an instance call.
enum MatchMode {
  IgnoreCase,
  MatchCase
};

struct Text {
  static int compare(const char *left, const char *right,
                     MatchMode mode = MatchCase);
  int compare(const char *other, MatchMode mode = MatchCase) const;
  int compare(const char *other, int start, int count) const;
};

int Text::compare(const char *left, const char *right, MatchMode)
{
  return left == right ? 0 : 1;
}

int Text::compare(const char *other, MatchMode) const
{
  return other ? 1 : 0;
}

int Text::compare(const char *other, int, int) const
{
  return other ? 1 : 0;
}

int main()
{
  return Text::compare("a", "b");
}
