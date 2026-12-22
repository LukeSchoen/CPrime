#include <regex>
#include <string>

int main() {
  std::regex grouped("a(b+)c");
  std::cmatch matches;
  if (!std::regex_search("xxabbbcyy", matches, grouped)) return 1;
  if (matches.position() != 2 || matches.str() != "abbbc") return 2;
  if (matches.size() != 2 || matches[1].str() != "bbb") return 3;
  std::regex alternate("a|ab");
  if (!std::regex_match("ab", alternate) || std::regex_match("abc", alternate)) return 4;
  if (!std::regex_match("Hello", std::regex("hello", std::regex::icase))) return 5;
  if (!std::regex_match(L"wide", std::wregex(L"w.de"))) return 6;
  bool rejected = false;
  try { std::regex bad("["); } catch (const std::regex_error&) { rejected = true; }
  return rejected ? 0 : 7;
}
