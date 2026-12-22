// The shipped <random> fence: the standard's own anchor for MT19937.  A
// default-seeded `std::mt19937` returns 4123659995 on its 10000th call
// ([rand.predef]/1 plus the engine's tempering), so the header is checked
// against the standard rather than against itself.  The golden is recorded from
// cpc, per the golden rule.
extern "C" int printf(const char*, ...);
#include <random>

int main() {
  std::mt19937 engine;
  unsigned long value = 0;
  for (int i = 0; i < 10000; i++) value = engine();
  printf("%lu\n", value);
  std::mt19937 seeded(1u);
  unsigned first = (unsigned)seeded();
  unsigned second = (unsigned)seeded();
  if (first == second) return 1;
  return value == 4123659995ul ? 0 : 2;
}
