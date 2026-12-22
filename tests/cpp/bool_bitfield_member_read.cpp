// A bool bit-field must inspect only its own bit in the shared storage unit.
// Other bits in that unit must not make an unset bit-field read as true.
#include <cstdio>

struct Flags {
  bool first : 1;
  bool second : 1;
  bool third : 1;
};

int main() {
  unsigned char storage[sizeof(Flags) + 8] = {};
  Flags *flags = (Flags *)storage;
  storage[0] = 0xf8;

  int first = flags->first ? 1 : 0;
  int second = flags->second ? 1 : 0;
  flags->first = flags->second = flags->third = false;
  int after_first = flags->first ? 1 : 0;
  int after_second = flags->second ? 1 : 0;
  int after_third = flags->third ? 1 : 0;
  std::printf("%d %d %d %d %d\n", first, second, after_first, after_second,
              after_third);
  return first == 0 && second == 0 && after_first == 0 && after_second == 0
             && after_third == 0
         ? 0
         : 1;
}
