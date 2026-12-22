// The shipped <charconv>, the integer half: `to_chars`/`from_chars` with the two
// result structs and `errc::invalid_argument` for a prefix that is not a number.
// Every line is recorded from cpc, and only the shapes both compilers agree on
// are here.  A corpus case can only assert behavior the oracle also provides.
#include <charconv>
#include <cstdio>

int main() {
  int ok = 0;
  const char* text = "42";
  int value = 0;
  std::from_chars_result r = std::from_chars(text, text + 2, value);
  if (r.ec == std::errc() && value == 42 && r.ptr == text + 2) ok++;
  char buffer[8] = {0};
  std::to_chars_result w = std::to_chars(buffer, buffer + 8, 42);
  if (w.ec == std::errc() && w.ptr == buffer + 2 && buffer[0] == '4' && buffer[1] == '2') ok++;
  int negative = 0;
  const char* minus = "-17";
  std::from_chars_result r2 = std::from_chars(minus, minus + 3, negative);
  if (r2.ec == std::errc() && negative == -17) ok++;
  std::printf("%d\n", ok);
  return ok == 3 ? 0 : 1;
}
