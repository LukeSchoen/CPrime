// An unqualified member call uses the complete static/non-static family.  The
// static declaration must not suppress the implicit object needed by the
// viable instance overload.
struct Text {
  static int compare(const char *left, const char *right, int mode = 0);
  int compare(const char *other) const;
  int compare(const char *other, int start, int count) const;

  int check(const char *other) const
  {
    return compare(other);
  }
};

int Text::compare(const char *left, const char *right, int)
{
  return left == right ? 0 : 1;
}

int Text::compare(const char *other) const
{
  return other ? 1 : 0;
}

int Text::compare(const char *, int, int) const
{
  return 1;
}

int main()
{
  Text text;
  return text.check("value") == 1 ? 0 : 1;
}
