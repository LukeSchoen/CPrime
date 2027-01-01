// EXPECT_EXIT: 0
// EXPECT_STDOUT:
// C++17 [string.find]: basic_string publishes the four find overloads the
// standard declares.  The consumer reached them through boost::tokenizer's
// char_separator, whose dropped-delimiter string asks find(Char) whether a
// character is a delimiter.
#include <string>

int main()
{
  std::string text("alpha,beta,gamma");
  std::string needle("beta");
  if (text.find(',') != 5) return 1;
  if (text.find(',', 6) != 10) return 2;
  if (text.find(';') != std::string::npos) return 3;
  if (text.find("beta") != 6) return 4;
  if (text.find("beta", 7) != std::string::npos) return 5;
  if (text.find(needle) != 6) return 6;
  if (text.find(needle, 7) != std::string::npos) return 7;
  if (text.find("beta!", 0, 4) != 6) return 8;
  if (text.find("beta!", 7, 4) != std::string::npos) return 9;
  if (text.find(",", 5, 0) != 5) return 10;
  std::string empty;
  if (empty.find("") != 0) return 11;
  if (text.find("", text.size()) != text.size()) return 12;
  if (text.find("", text.size() + 1) != std::string::npos) return 13;
  if (empty.find('x') != std::string::npos) return 14;
  std::wstring wide(L"wide,text");
  if (wide.find(L',') != 4 || wide.find(L"text") != 5) return 15;
  return 0;
}
