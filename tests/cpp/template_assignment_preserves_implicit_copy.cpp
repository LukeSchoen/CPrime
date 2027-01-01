static int template_calls;

struct Value {
  template <int N>
  void operator=(const Value&) { ++template_calls; }
  int value;
};

int main() {
  Value first{3};
  Value second{7};
  first = second;
  return template_calls != 0 || first.value != 7;
}
