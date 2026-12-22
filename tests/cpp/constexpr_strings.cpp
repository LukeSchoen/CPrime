// A string literal is an *object*: the bytes its escapes name live in the
// image, and the literal's value is the array they fill.  A `constexpr`
// pointer bound to one therefore needs a real address at compile time, and the
// constant evaluator builds the literal's own array in its memory to be that
// address - `static_assert(plain[1] == '\n')` reads the same bytes the compiled
// literal holds.
//
// Two rules decide what those bytes are, and both are shared with the run-time
// lowering rather than restated: the *encoding prefix* picks the element type
// (`char`/`u8`, `char16_t`, `char32_t`, `wchar_t`), and a universal character
// name (`\uXXXX` / `\UXXXXXXXX`) is one *code point* carried in that type -
// UTF-8 in a narrow literal, a surrogate pair in a `char16_t` one, one element
// in a `char32_t` one.  A raw string is the opposite: its characters are the
// file's, not escapes, and a CRLF inside it is one newline (translation phase 1).
extern "C" int printf(const char*, ...);

constexpr const char* plain = "a\nb";           // an escaped narrow literal
constexpr const char* raw = R"tag(a\nb)tag";    // a raw one: `\n` is two bytes
constexpr const char16_t* u16 = u"a\u0041";     // a UCN in a char16_t string
constexpr const char32_t* u32 = U"\U0001F600";  // one code point, one element
constexpr const char* utf8 = u8"\U0001F600";    // the same point, four bytes
constexpr char16_t wide[] = u"\U0001F600";      // ... and a surrogate pair here
constexpr char32_t wide32[] = U"ab";
constexpr const char* multiline = R"(x
y)";

static_assert(sizeof(u8"\U0001F600") == 5);              // four bytes + NUL
static_assert(sizeof(u"\U0001F600") == 3 * sizeof(char16_t));
static_assert(sizeof(U"\U0001F600") == 2 * sizeof(char32_t));
static_assert(sizeof(u"ab" u"cd") == 5 * sizeof(char16_t));
static_assert(plain[1] == '\n' && plain[2] == 'b');
static_assert(raw[1] == '\\' && raw[2] == 'n');
static_assert(u16[1] == 0x41 && u16[2] == 0);
static_assert(u32[0] == 0x1F600 && u32[1] == 0);
static_assert((unsigned char)utf8[0] == 0xF0 && (unsigned char)utf8[3] == 0x80);
static_assert(wide[0] == 0xD83D && wide[1] == 0xDE00 && wide[2] == 0);
static_assert(wide32[1] == 'b' && wide32[2] == 0);
static_assert(multiline[1] == '\n' && multiline[2] == 'y');
// The encoding prefix is part of the literal's type, not of its character.
static_assert(L'y' == 121 && u'y' == 121 && U'y' == 121 && u8'y' == 121);
// `__null` is the pointer-sized null constant a GNU-compatible header writes.
static_assert(__null == 0 && sizeof(__null) == sizeof(void*));
// A `constexpr` *function template* called with its template arguments written
// runs its own body at compile time.
template <char16_t C> constexpr char16_t character() { return C; }
template <char32_t C> constexpr char32_t character32() { return C; }
static_assert(character<u'z'>() == u'z');
static_assert(character32<U'\U0001F600'>() == 0x1F600);

int main() {
  printf("%d %d %d\n", (int)sizeof(u8"\U0001F600"), (int)sizeof(u"\U0001F600"),
         (int)sizeof(U"\U0001F600"));
  printf("%d %d %d\n", (int)plain[1], (int)raw[1], (int)raw[2]);
  printf("%d %d\n", (int)u16[1], (int)u32[0]);
  printf("%d %d %d\n", (int)(unsigned char)utf8[0], (int)(unsigned char)utf8[3],
         (int)utf8[3]);
  printf("%d %d %d\n", (int)wide[0], (int)wide[1], (int)wide[2]);
  printf("%d %d %d\n", (int)wide32[0], (int)wide32[1], (int)wide32[2]);
  printf("%d %d\n", (int)multiline[1], (int)multiline[2]);
  printf("%d %d %d %d\n", (int)L'y', (int)u'y', (int)U'y', (int)u8'y');
  printf("%d %d %d\n", (int)character<u'z'>(), (int)character32<U'\U0001F600'>(),
         (int)(char)character<u'a'>());
  return plain[1] != '\n' || raw[2] != 'n' || wide[1] != 0xDE00;
}
