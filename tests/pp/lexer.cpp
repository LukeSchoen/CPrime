// The lexer's own corpus: everything the token set has to get right, in one
// file.  This is an input to the token gate (G1.2), not a program.

// punctuators, maximal munch
auto a = b ->* c;
auto r = b <=> c;
auto s = b <<= c;
auto t = b ... c;
auto u = b %:%: c;
auto v = b <: c :>;
auto w = b ## c;
auto x = b ## c;

// pp-numbers
int d1 = 1'000;
auto d2 = 0x1p-3f;
auto d3 = 1.5e+10;
auto d4 = 07'7LLu;
auto d5 = .5;

// literals, prefixes, suffixes
const char* s1 = u8R"delim(a\b)delim"_km;
char c1 = u'\x41';
wchar_t w1 = L'\n';
const char* s2 = "adjacent" "strings";

// splicing: the spelling below is one token, `splicedname`
int spliced\
name = 1;

// the keywords, so the case table is exercised as a table
static constexpr unsigned long long big = 1;
template <class T> struct S { typename T::type* p; };
namespace n { using A = int; }
try { throw 1; } catch (...) { delete[] nullptr; }
