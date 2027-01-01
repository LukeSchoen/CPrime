// EXPECT_EXIT: 0
// EXPECT_COMPILE_ARGS: -Werror
#include <system_error>

/* A non-member operator that takes, for an enum operand, a class the enum
   converts into needs a user-defined conversion, so it is a worse match than
   the built-in enum comparison and must not be chosen. */
enum class Mode { off = 0, on = 1 };
struct Box {
  Box(Mode) {}
};
bool operator==(Mode, const Box &) { return false; }

/* The same shape for an unscoped enum: operator==(Legacy, int) needs an
   enum-to-int conversion for the right operand that the built-in does not. */
enum Legacy { legacy_zero = 0 };
bool operator==(Legacy, int) { return false; }

/* A user-declared operator with an exact enum parameter must still beat the
   built-in; returning false lets the caller prove it was the one called. */
enum class Exact { value = 0 };
bool operator==(Exact, Exact) { return false; }

struct Scalar {
  Scalar(int) {}
};
bool operator==(int, const Scalar &) { return false; }

int main() {
  if (!(Mode::off == Mode::off)) return 1;
  if (Mode::off != Mode::off) return 2;
  if (legacy_zero != legacy_zero) return 3;

  /* The real shape: comparing two std::errc values, whose runtime header
     declares operator==(errc, const error_code&) and its error_condition
     sibling; both need a user-defined conversion and must lose. */
  std::errc e = std::errc::invalid_argument;
  if (!(e == std::errc::invalid_argument)) return 4;
  if (e != std::errc::invalid_argument) return 5;
  if (e == std::errc::result_out_of_range) return 6;

  /* Control: an exact user operator beats the built-in (it returns false). */
  if (Exact::value == Exact::value) return 7;

  /* Control: with int operands the built-in comparison is exact against a
     class-conversion candidate, exactly as the enum case now is. */
  if (!(1 == 1)) return 8;
  return 0;
}
