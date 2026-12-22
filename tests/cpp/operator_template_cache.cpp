// A template instantiated in an enclosing scope is also cached as a concrete
// symbol.  Looking the operator up from a nested scope must not count that
// cached copy as a second overload beside its template primary.
extern "C" int printf(const char*, ...);

struct Text {
  int value;
  Text(int v = 0) : value(v) {}
};

Text operator+(const Text& a, const Text& b) {
  return Text(a.value + b.value);
}

template<typename T>
Text operator+(const Text&, const T&) {
  return Text(100);
}

template<typename T>
Text operator+(const T&, const Text&) {
  return Text(200);
}

void warmup() {
  Text a(1);
  Text b(2);
  Text sum = a + b;
  (void)sum;
}

int main() {
  warmup();
  auto run = []() {
    Text a(3);
    Text b(4);
    Text sum = a + b;
    return sum.value;
  };
  int result = run();
  printf("%d\n", result);
  return result;
}
