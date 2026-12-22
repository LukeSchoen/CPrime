#include <codecvt>
#include <string>

int main() {
  const char text[] = "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";
  std::wstring_convert<std::codecvt_utf8_utf16<wchar_t> > wide;
  std::wstring converted = wide.from_bytes(text, text + 10);
  if (converted.size() != 5) return 1;
  if (converted[1] != 0x00E9 || converted[2] != 0x20AC) return 2;
  if (converted[3] != 0xD83D || converted[4] != 0xDE00) return 3;
  if (wide.converted() != 10) return 4;
  if (wide.to_bytes(converted) != std::string(text)) return 5;

  std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t> points;
  std::u32string converted_points = points.from_bytes(text, text + 10);
  if (converted_points.size() != 4 || converted_points[3] != 0x1F600) return 6;
  if (points.to_bytes(converted_points) != std::string(text)) return 7;
  return 0;
}
