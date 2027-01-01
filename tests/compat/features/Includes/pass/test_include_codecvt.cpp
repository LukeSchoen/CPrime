// EXPECT_EXIT: 0
// <codecvt> did not exist, so `#include <codecvt>` reported `include file
// 'codecvt' not found`; 3rdParty\Lua\include\sol.hpp:5959 includes it and its
// string getters and pushers hold a std::wstring_convert of
// std::codecvt_utf8_utf16<wchar_t>, std::codecvt_utf8_utf16<char16_t> and
// std::codecvt_utf8<char32_t>.  The facet base now lives in <locale>, and this
// header carries codecvt_mode, the three UTF facets and wstring_convert.
#include <codecvt>
#include <string>

/* "A", U+00E9 (2 UTF-8 bytes), U+20AC (3 bytes) and U+1F600 (4 bytes). */
static const char utf8_text[] = "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";

int main()
{
  const char* first = utf8_text;
  const char* last = utf8_text + 10;

  /* The wchar_t facet sol.hpp's wide-string getter builds: UTF-8 to UTF-16
     code units and back, with the supplementary plane as a surrogate pair. */
  std::wstring_convert<std::codecvt_utf8_utf16<wchar_t> > wide;
  std::wstring converted = wide.from_bytes(first, last);
  if (converted.size() != 5) return 1;
  if ((unsigned)converted[0] != 0x41u || (unsigned)converted[1] != 0xE9u) return 2;
  if ((unsigned)converted[2] != 0x20ACu) return 3;
  if ((unsigned)converted[3] != 0xD83Du || (unsigned)converted[4] != 0xDE00u) return 4;
  if (wide.converted() != 10) return 5;
  std::string back = wide.to_bytes(converted.data(), converted.data() + converted.size());
  if (back != std::string(utf8_text)) return 6;

  /* The char16_t and char32_t spellings the getters and pushers use. */
  std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> u16;
  std::u16string text16 = u16.from_bytes(first, last);
  if (text16.size() != 5) return 7;
  if (text16[3] != (char16_t)0xD83Du || text16[4] != (char16_t)0xDE00u) return 8;
  if (u16.to_bytes(text16.data(), text16.data() + text16.size()) != std::string(utf8_text)) return 9;

  std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t> u32;
  std::u32string text32 = u32.from_bytes(first, last);
  if (text32.size() != 4) return 10;
  if (text32[1] != (char32_t)0xE9u || text32[3] != (char32_t)0x1F600u) return 11;
  if (u32.to_bytes(text32.data(), text32.data() + text32.size()) != std::string(utf8_text)) return 12;

  /* codecvt_utf16 writes big-endian units unless little_endian is asked for. */
  std::codecvt_utf16<char32_t> utf16;
  std::mbstate_t state = std::mbstate_t();
  char32_t points[2];
  char bytes[6];
  const char32_t* next_in;
  char* next_out;
  points[0] = (char32_t)0x41u;
  points[1] = (char32_t)0x1F600u;
  if (utf16.out(state, points, points + 2, next_in, bytes, bytes + 6, next_out)
      != std::codecvt_base::ok) return 13;
  if ((unsigned char)bytes[0] != 0x00 || (unsigned char)bytes[1] != 0x41) return 14;
  if ((unsigned char)bytes[2] != 0xD8 || (unsigned char)bytes[3] != 0x3D) return 15;
  if ((unsigned char)bytes[4] != 0xDE || (unsigned char)bytes[5] != 0x00) return 16;
  char32_t round[2];
  const char* next_bytes;
  char32_t* next_point;
  if (utf16.in(state, bytes, bytes + 6, next_bytes, round, round + 2, next_point)
      != std::codecvt_base::ok) return 17;
  if (round[0] != (char32_t)0x41u || round[1] != (char32_t)0x1F600u) return 18;

  /* A malformed byte reports the error string the converter was built with. */
  std::wstring_convert<std::codecvt_utf8_utf16<wchar_t> > strict(
      std::string("byte"), std::wstring(L"wide"));
  const char malformed[] = "\xFF";
  if (strict.from_bytes(malformed, malformed + 1) != std::wstring(L"wide")) return 19;
  return 0;
}
