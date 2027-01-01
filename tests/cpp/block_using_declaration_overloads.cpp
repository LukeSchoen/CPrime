namespace first {
template <typename T> int equal(T, int) { return 1; }
}
namespace second {
template <typename T> int equal(T, double) { return 2; }
}
namespace count {
int exact() { return 7; }
}
namespace fallback {
template <typename T> int exact(T, long) { return 8; }
}

int merged_templates(int value) {
  using first::equal;
  using second::equal;
  return equal(value, 1);
}

int merged_function_and_template() {
  using count::exact;
  using fallback::exact;
  return exact();
}

int main() {
  return merged_templates(4) == 1 && merged_function_and_template() == 7 ? 0 : 1;
}
