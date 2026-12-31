struct Pair {
  int value;
};

// These definitions are first in this translation unit.  Their names must not
// depend on which unrelated overloads another translation unit declared first.
Pair operator+(Pair left, Pair right) {
  return Pair{left.value + right.value};
}

int choose(double value) {
  return value > 0.0 ? 7 : -1;
}

int separate_lambda_def(int value) {
  auto add = [value](int input) { return input + value; };
  return add(10);
}
