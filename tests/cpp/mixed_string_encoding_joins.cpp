#define WIDE_PREFIX u"b"

constexpr const char16_t joined_utf16[] = "\x123" WIDE_PREFIX R"(c)";
constexpr const char32_t joined_utf32[] = "a" U"\U0001F600";
constexpr const wchar_t joined_wide[] = L"x" "y";
constexpr const char joined_narrow[] = "a" u8"b" "c";

static_assert(joined_utf16[0] == 0x123);
static_assert(joined_utf16[1] == u'b');
static_assert(joined_utf16[2] == u'c');
static_assert(sizeof(joined_utf16) == 4 * sizeof(char16_t));
static_assert(joined_utf32[0] == U'a');
static_assert(joined_utf32[1] == 0x1F600);
static_assert(joined_wide[1] == L'y');
static_assert(joined_narrow[2] == 'c');

int main() {
  return joined_utf16[1] != u'b' || joined_utf32[1] != 0x1F600
      || joined_wide[0] != L'x' || joined_narrow[2] != 'c';
}
