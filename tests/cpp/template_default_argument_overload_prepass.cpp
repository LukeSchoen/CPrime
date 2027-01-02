// A template overload with a default argument must still replay that default
// when a non-template overload exists.  The default evaluates here, so the
// test detects omission independently of what an unfilled register happened to
// contain.
static int default_evaluations = 0;

static int default_value() {
  ++default_evaluations;
  return 10;
}

template <class T>
int classify(T value, int extra = default_value()) {
  return (int)value + extra;
}

inline int classify(double value) {
  return (int)value - 100;
}

int main() {
  if (classify(2) != 12) return 1;
  return default_evaluations == 1 ? 0 : 2;
}
