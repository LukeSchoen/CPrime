// The shipped `<chrono>`: durations, `duration_cast`, the rounding helpers, the
// clocks and `time_point`.  Every printed number is a value the standard fixes,
// so the case is a fence on the arithmetic rather than on the clock - the clock
// half only asks the questions that must be true of any clock (monotonic for
// `steady_clock`, and a `system_clock` `to_time_t`/`from_time_t` round trip).
//
// Every name is written qualified, because two spellings of the standard's
// syntax are still owed and are recorded as such rather than fenced here: the
// function-scope `using namespace std::chrono;` that would nominate these
// names unqualified (`test_chrono_duration_rounding.cpp`), and the *use* half of
// the `chrono_literals` suffixes - `5s` must become `operator""s(5)`, which the
// declarator side already parses (`test_chrono_literal_suffixes.cpp`).
#include <chrono>
#include <cstdio>

int main() {
  typedef std::chrono::seconds seconds;
  typedef std::chrono::milliseconds milliseconds;
  typedef std::chrono::microseconds microseconds;
  typedef std::chrono::system_clock system_clock;
  typedef std::chrono::steady_clock steady_clock;

  seconds one_s(1);
  milliseconds two_fifty(250);
  std::printf("%d %d\n", (int)one_s.count(), (int)two_fifty.count());

  // Truncation, and the negative direction truncating toward zero.
  std::printf("%d %d\n",
              (int)std::chrono::duration_cast<seconds>(milliseconds(1500)).count(),
              (int)std::chrono::duration_cast<seconds>(milliseconds(-1500)).count());
  std::printf("%d\n", (int)std::chrono::duration_cast<milliseconds>(one_s).count());

  // floor / ceil / round of the same input: 1, 2, 2.
  std::printf("%d %d %d\n",
              (int)std::chrono::floor<seconds>(milliseconds(1500)).count(),
              (int)std::chrono::ceil<seconds>(milliseconds(1500)).count(),
              (int)std::chrono::round<seconds>(milliseconds(1500)).count());
  // round is half-up: 1499ms rounds to 1, 1500ms to 2.
  std::printf("%d %d\n",
              (int)std::chrono::round<seconds>(milliseconds(1499)).count(),
              (int)std::chrono::round<seconds>(milliseconds(1500)).count());

  // Same-period arithmetic and comparison.
  milliseconds sum = milliseconds(1500) + two_fifty;
  std::printf("%d %d %d\n", (int)sum.count(), (int)(sum > two_fifty),
              (int)(two_fifty * 2 == milliseconds(500)));

  // Clocks.  `steady_clock` only has to move forward or stand still; the
  // system clock's two conversions are exact inverses of one another.
  steady_clock::time_point a = steady_clock::now();
  std::printf("%d\n", (int)steady_clock::is_steady);

  system_clock::time_point t = system_clock::from_time_t(12345);
  std::printf("%d\n", (int)system_clock::to_time_t(t));
  std::printf("%d\n", (int)(system_clock::to_time_t(system_clock::now()) > 0));

  // `time_point` *non-member operators* are deliberately not used here.  A free
  // function template whose declarator begins with a template-id
  // (`time_point<Clock, Duration> operator+`, and the comparison operators)
  // is captured as an out-of-line member definition of `time_point` and the
  // replay fails while the class instance is built - `chrono:187:39` and
  // `chrono:222:16 an out-of-line member definition needs a parameter list`.
  // `time_point` itself is still constructed, inspected and converted below
  // and above; the operators are recorded as owed, not fenced.
  system_clock::time_point later = system_clock::from_time_t(12346);
  std::printf("%d\n", (int)system_clock::to_time_t(later));
  (void)a;
  return 0;
}
