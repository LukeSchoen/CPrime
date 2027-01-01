// EXPECT_EXIT: 0
// C++17 [ios.base] gives basic_ios::widen and narrow, which delegate to the
// stream locale's ctype<char_type> facet.  boost::date_time's formatter uses
// std::setfill(ss.widen('0')), so that member call is the consumer shape.
#include <iomanip>
#include <sstream>

int main()
{
  std::ostringstream narrow;
  if (narrow.widen('0') != '0') return 1;
  if (narrow.narrow('0', '?') != '0') return 2;
  narrow << std::setw(2) << std::setfill(narrow.widen('0')) << 7;
  if (narrow.str() != "07") return 3;
  if (std::use_facet<std::ctype<char> >(narrow.getloc()).widen('a') != 'a')
    return 4;

  std::wostringstream wide;
  if (wide.widen('0') != L'0') return 5;
  if (wide.narrow(L'0', '?') != '0') return 6;
  if (wide.narrow((wchar_t)0x100, '?') != '?') return 7;
  return 0;
}
