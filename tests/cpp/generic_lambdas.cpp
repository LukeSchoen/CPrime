// A generic lambda is a closure whose operator() is a member template.  The
// measured shape is one deduced `auto` parameter, instantiated per call type.
template <class T>
T apply_identity(T value) {
  auto add_one = [](auto item) { return static_cast<int>(item) + 1; };
  return add_one(value);
}

int main() {
  auto twice = [](auto value) { return static_cast<int>(value) * 2; };
  if (twice(21) != 42) return 1;
  if (apply_identity(6) != 7) return 2;
  return 0;
}
