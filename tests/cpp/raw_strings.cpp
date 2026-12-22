// A *raw* string ([lex.string]/6) is not an escaped string: `R"(a\nb)"` holds
// four characters - `a`, a backslash, `n`, `b` - and the delimiter between the
// opening quote and the `(` says which `)delim"` ends it.  Decoding it the
// escaped way turned that literal into three characters and a newline, which is
// a silent wrong answer rather than a rejection: `sizeof(R"(a\nb)")` read
// twelve and `strlen` read five.
//
// The same walk answers `sizeof` of a string literal without parsing an
// expression, because the literal's type is the array the prefix types it as:
// no prefix (or `u8`) `char`, `u` `char16_t`, `U` `char32_t`, `L` `wchar_t`,
// each decoded byte one element plus the terminator.
extern "C" int printf(const char*, ...);
extern "C" unsigned long long strlen(const char*);

int main() {
  const char* plain = R"(a\nb)";
  const char* delimited = R"tag(b"c)tag";
  const wchar_t* wide = LR"(w\tx)";
  const char* utf8 = u8R"(u8)";
  printf("%d %s\n", (int)strlen(plain), plain);
  printf("%d %s\n", (int)strlen(delimited), delimited);
  printf("%d %d\n", (int)strlen(utf8), (int)sizeof(u8R"(u8)"));
  printf("%d %d %d %d\n", (int)wide[0], (int)wide[1], (int)wide[2], (int)wide[3]);

  // Cover each raw-string element type. Wide-character ABI behavior has its own
  // fence in `wide_characters.cpp`.
  printf("%d %d %d %d\n", (int)sizeof("abcd"), (int)sizeof(u"ab"),
         (int)sizeof(U"ab"), (int)sizeof(u8"ab"));
  printf("%d\n", (int)(sizeof(L"ab") / sizeof(wchar_t)));
  printf("%d %d\n", (int)sizeof(R"(a\nb)"), (int)sizeof(R"tag(a\nb)tag"));
  printf("%d %d %d\n", (int)sizeof(""), (int)sizeof(u""), (int)sizeof(R"()"));

  printf("%d %d\n", (int)sizeof(__null), (int)sizeof(void*));
  return 0;
}
