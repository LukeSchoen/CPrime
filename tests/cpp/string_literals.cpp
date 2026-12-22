// A string literal's *prefix* decides its element type ([lex.string]): `L` is
// wchar_t, `u` char16_t, `U` char32_t, and no prefix (or `u8`) char.  Every
// string token used to be typed `char[n]` whatever its prefix, so `L"ship"`
// could not bind a `const wchar_t*` parameter or reach a wide constructor.
extern "C" int printf(const char*, ...);

int first_wide(const wchar_t* s) { return (int)s[0]; }
int second_u16(const char16_t* s) { return (int)s[1]; }
int second_u32(const char32_t* s) { return (int)s[1]; }
int first_char(const char* s) { return (int)s[0]; }

int main() {
  const wchar_t* text = L"ship";
  printf("%d %d %d %d %d %d\n", first_char("abc"), first_wide(L"ship"),
         (int)text[0], (int)(sizeof(L"ship") / sizeof(wchar_t)),
         second_u16(u"ab"), second_u32(U"ab"));
  return 0;
}
