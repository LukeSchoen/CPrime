// EXPECT_EXIT: 0
// The [cctype.syn] names must be in namespace std, not only the global
// namespace: boost/token_functions.hpp calls std::isspace / std::ispunct
// because BOOST_NO_STDC_NAMESPACE is not defined for CPC, so its own `using`
// fallback is not compiled.
#include <cctype>

int main()
{
  if (!std::isalnum('7')) return 1;
  if (!std::isalpha('q')) return 2;
  if (!std::isblank(' ')) return 3;
  if (!std::iscntrl('\n')) return 4;
  if (!std::isdigit('4')) return 5;
  if (!std::isgraph('!')) return 6;
  if (!std::islower('a')) return 7;
  if (!std::isprint(' ')) return 8;
  if (!std::ispunct(';')) return 9;
  if (!std::isspace('\t')) return 10;
  if (!std::isupper('Z')) return 11;
  if (!std::isxdigit('f')) return 12;
  if (std::toupper('a') != 'A') return 13;
  if (std::tolower('A') != 'a') return 14;
  if (std::isalpha('1')) return 15;
  if (std::isspace('x')) return 16;
  if (std::ispunct('x')) return 17;
  // The global C names stay available alongside the imported ones.
  if (!::isspace(' ')) return 18;
  return 0;
}
