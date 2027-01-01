// EXPECT_EXIT: 0
// EXPECT_STDOUT:
// C++17 [string.operator+]: operator+(charT, const basic_string&) is a standard
// overload found by ADL on the right operand.  The consumer reached it through
// boost::date_time's period formatter (`charT + string + charT + string ...`).
#include <string>

int main()
{
  std::string text("abc");
  std::string leading = 'x' + text;               // charT + lvalue basic_string
  std::string leading_rvalue = 'x' + std::string("yz"); // charT + rvalue basic_string
  std::wstring wide(L"ab");
  std::wstring wide_leading = L'q' + wide;

  // The chained consumer shape: char literals around string operands.
  char open = '[', slash = '/', close = ']';
  std::string left("b"), right("m"), tail("t");
  std::string joined = open + left + slash + right + tail + close;

  if (leading != "xabc") return 1;
  if (leading_rvalue != "xyz") return 2;
  if (wide_leading != L"qab") return 3;
  if (joined != "[b/mt]") return 4;
  if (leading.size() != 4 || wide_leading.size() != 3 || joined.size() != 6) return 5;
  return 0;
}
