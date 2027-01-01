/* C++17 [string.access] gives basic_string::at, which throws
   std::out_of_range for a position past the end.  The runtime's <string>
   published operator[] only, so boost::date_time's
   `spec_str.at(pos)` / `s.at(0)` reported "no matching member function".
   <string> is parsed before <stdexcept> can define std::out_of_range when a
   translation unit includes <stdexcept> first, and <stdexcept> itself needs
   the string types, so the failure is raised by the runtime entry declared
   next to the member. */
// EXPECT_EXIT: 0
#include <string>
#include <stdexcept>
#include <cstddef>

int main()
{
  std::string text("abc");
  if (text.at(0) != 'a') return 1;
  if (text.at(2) != 'c') return 2;
  text.at(1) = 'B';
  if (text != "aBc") return 3;

  const std::string constant("xy");
  if (constant.at(1) != 'y') return 4;

  try
  {
    text.at(3);
    return 5;
  }
  catch (const std::out_of_range &)
  {
  }
  try
  {
    constant.at(9);
    return 6;
  }
  catch (const std::out_of_range &)
  {
  }
  return 0;
}
