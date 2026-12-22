// Chained assignment to bitfields yields the assigned bitfield value, not the
// whole storage unit.  Nonzero bits elsewhere in the unit must not make a
// zeroed bitfield read back as true.
#include <cstdio>

struct Flags {
  unsigned first : 1;
  unsigned second : 1;
  unsigned third : 1;
  unsigned rest : 29;
};

int main() {
  Flags flags = {};
  flags.rest = 0x1fffffff;
  flags.first = flags.second = flags.third = 0;
  Flags *ptr = &flags;
  int first_cond = ptr->first ? 1 : 0;
  int second_cond = 0;
  if (ptr->second) second_cond = 1;
  std::printf("%u %u %u %d %d\n", flags.first, flags.second, flags.third,
              first_cond, second_cond);
  return flags.first == 0 && flags.second == 0 && flags.third == 0
             && first_cond == 0 && second_cond == 0
         ? 0
         : 1;
}
