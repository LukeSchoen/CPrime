// EXPECT_COMPILE_ARGS: -std=c++17
// C++17 by-value `auto` deduction uses the by-value parameter rules, so an
// array or function value decays to a pointer.  Keeping the raw array type
// made `auto p = values[0];` (and any member array) fail with a bogus
// "'{' expected (got '<eof>')" diagnostic.

int sample();
int values[2][3];

int main()
{
  auto row = values[0];   // int*
  auto whole = values;    // int (*)[3]
  auto fn = sample;       // int (*)()
  auto text = "abc";      // const char*
  int (*row_check)[3] = whole;
  row[1] = 5;
  whole[1][2] = 7;
  (void)row_check;
  return row == values[0] && row[1] == 5 && whole[1][2] == 7
         && fn == sample && text[0] == 'a'
         && sizeof(row) == sizeof(int *) ? 0 : 1;
}

int sample()
{
  return 11;
}
