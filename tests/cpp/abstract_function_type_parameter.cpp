void takes_function(int(int, int));
void takes_pointer(int (*)(int, int));

int add(int left, int right) { return left + right; }

int main() {
  int (*pointer)(int, int) = add;
  return pointer(2, 3) == 5 ? 0 : 1;
}
