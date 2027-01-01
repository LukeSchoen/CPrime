constexpr int run(int input) {
  if (int value = input) return value + 1;
  else return value + 3;
}

constexpr int scoped(int input) {
  int value = 19;
  if (int seed = input + 1; int value{seed - 2}) return ++value;
  else value += seed;
  return value;
}

constexpr int ref_condition(int input) {
  if (int& value = input) value += 2;
  else value = 4;
  return input;
}

constexpr int loops(int input) {
  int result = 0;
  while (int value = input--) {
    if (value == 2) continue;
    result += value;
  }
  for (int index = 0; int value{4 - index}; ++index, result += value) {
    if (value == 2) continue;
    if (value == 1) break;
    result += 10;
  }
  return result;
}

constexpr float unsigned_power() {
  float value{1ULL << 63};
  return value;
}

static_assert(run(4) == 5 && run(0) == 3);
static_assert(scoped(4) == 4 && scoped(1) == 19);
static_assert(ref_condition(1) == 3 && ref_condition(0) == 4);
static_assert(loops(4) == 37);
static_assert(unsigned_power() == 9223372036854775808.0f);

int main() { return 0; }
