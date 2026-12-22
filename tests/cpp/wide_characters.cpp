// The target's `wchar_t` is 16 bits (the Microsoft ABI) and a wide literal is
// encoded in it: `sizeof(wchar_t) == 2`, `L"abc"` is three 16-bit elements plus
// a 16-bit terminator, and the CRT's `wcslen` answers 3.  Reading `wchar_t` as
// `int` made each element four bytes, so `wcslen(L"abc")` read a 16-bit `a`
// then a zero and answered 1 - a silent wrong answer at every wide call - and
// it made `L'q' + wide_string` find no overload.  A wide character's type is
// `wchar_t`, distinct from `unsigned short`.
#include <cwchar>
#include <string>
#include <stddef.h>
extern "C" int printf(const char*, ...);

static int bytes_are_utf16() {
  const wchar_t* s = L"abc";
  const unsigned char* raw = (const unsigned char*)s;
  return raw[0] == 0x61 && raw[1] == 0x00 && raw[2] == 0x62 && raw[3] == 0x00;
}

int main() {
  int ok = (int)sizeof(wchar_t) == 2;
  ok = ok && std::wcslen(L"abc") == 3;
  ok = ok && bytes_are_utf16();
  ok = ok && sizeof(L"abc") == 8;          // three elements and a terminator

  std::wstring wide(L"ab");
  std::wstring leading = L'q' + wide;      // wide `charT + basic_string`
  ok = ok && leading == L"qab" && leading.size() == 3;

  printf("%d\n", ok);
  return ok ? 0 : 1;
}
