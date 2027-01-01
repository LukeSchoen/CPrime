typedef unsigned long long U;

static U answer() { return 42; }

int main() {
  U (*function)() = (U (*)())answer;
  int (*array_element)[4] = 0;
  return function() == 42 && !array_element ? 0 : 1;
}
