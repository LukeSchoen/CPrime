// EXPECT_EXIT: 0
// <csignal>, <csetjmp> and <clocale> were absent altogether, so the names
// their [csignal.syn]/[csetjmp.syn]/[clocale.syn] surfaces owe namespace std
// could not be spelled at all: nlohmann/json.hpp includes <clocale> and both
// names std::lconv and calls std::localeconv().  Reaching <csetjmp> also
// needed two repairs behind the missing wrapper - <setjmp.h> could not be
// included from C++ at all (the always-injected cprimedefs.h declared
// `void longjmp()`, and C++ reads an empty parameter list as "no arguments",
// which conflicted with the SDK prototype), and a `::`-qualified typedef did
// not carry the typedef's attributes, so the imported std::jmp_buf lost the
// CRT buffer's 16-byte alignment and the intrinsic round trip faulted.
#include <clocale>
#include <csignal>
#include <csetjmp>

static std::jmp_buf resume;

int main()
{
  // <csignal>: the signal number type, both handlers, the SIG_* macros from
  // <signal.h>, and the identity between the imported and global names.
  std::sig_atomic_t delivered = 0;
  (void)delivered;
  void (*previous)(int) = std::signal(SIGINT, SIG_IGN);
  if (previous == SIG_ERR) return 1;
  if (std::raise(SIGINT) != 0) return 2;   /* SIGINT is ignored */
  std::signal(SIGINT, previous);
  if (std::signal != ::signal) return 3;
  if (std::raise != ::raise) return 4;

  // <csetjmp>: std::jmp_buf is the aligned CRT buffer and std::longjmp
  // resumes the frame with the value it was given; setjmp stays the macro.
  int value = 0;
  value = setjmp(resume);
  if (value == 0) std::longjmp(resume, 7);
  if (value != 7) return 5;
  if (std::longjmp != ::longjmp) return 6;

  // <clocale>: the struct and the two functions, plus the LC_* macros.
  const std::lconv* locale = std::localeconv();
  if (locale == 0 || locale->decimal_point == 0) return 7;
  if (std::setlocale(LC_ALL, "C") == 0) return 8;
  if (std::setlocale(LC_ALL, 0) == 0) return 9;
  if (std::localeconv != ::localeconv) return 10;
  if (std::setlocale != ::setlocale) return 11;

  return 0;
}
