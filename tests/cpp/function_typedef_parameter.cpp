// A parameter declared with a function typedef is adjusted to a function
// pointer, and naming it inside the body must load that pointer argument.
extern "C" int printf(const char*, ...);

typedef int Operation(int left, int right);

int addValues(int left, int right) {
  return left + right;
}

int apply(Operation operation, int left, int right) {
  return operation(left, right);
}

int main() {
  int result = apply(addValues, 20, 22);
  printf("%d\n", result);
  return result;
}
