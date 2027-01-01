struct Value { int fields[3]; };

constexpr Value first(int input) {
  return Value{{input, input + 1, input + 2}};
}

constexpr Value second(int input) {
  return Value{{input, input + 2, input + 4}};
}

constexpr int indirect_loop() {
  auto pointer = &first;
  for (int index = 0; index < 1; pointer = &second) ++index;
  return pointer(2).fields[2];
}

static_assert(indirect_loop() == 6);

int main() { return indirect_loop() != 6; }
