// Pointer arithmetic on a string literal produces the address, not the bytes
// stored at that address.  Passing `"text" + n` as an argument used to load a
// word from the literal's storage and hand that value to the callee.
extern "C" int printf(const char *, ...);

static int distance(const char *begin, const char *end) {
  return (int)(end - begin);
}

int main() {
  const char *end = "#MOVE" + 5;
  int inline_distance = distance("#MOVE", "#MOVE" + 5);
  int split_distance = distance("#MOVE", end);
  printf("%d %d %d\n", inline_distance, split_distance, (int)*end);
  return inline_distance == 5 && split_distance == 5 && *end == 0 ? 0 : 1;
}
