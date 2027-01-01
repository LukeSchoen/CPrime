struct Value {
  int fields[3];
};

constexpr Value make(int input) {
  return Value{{input, input + 1, input + 2}};
}

constexpr Value operator+(const Value &value, int amount) {
  return Value{{value.fields[0] + amount, value.fields[1],
                value.fields[2]}};
}

constexpr const Value &select(const Value &value, int &calls) {
  ++calls;
  return value;
}

constexpr int run() {
  Value first = make(3);
  Value second = make(7);
  Value third = first + 2;
  int calls = 0;
  Value copy = select(first, calls);
  copy.fields[0] += 4;
  return first.fields[0] + second.fields[0] + third.fields[0]
      + copy.fields[0] + calls;
}

static_assert(run() == 23);

int main() {
  return run() != 23;
}
