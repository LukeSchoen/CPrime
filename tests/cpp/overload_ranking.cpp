// Conversion ranking, exact-arity preference, null-pointer categories, and
// variadic register homes in one retained acceptance probe.
int node(const char *) { return 1; }
int node(const char *, const char *, ...) { return 2; }
int node(const void *, const char *, ...) { return 3; }
int choose(int) { return 4; }
int choose(...) { return 5; }
int choose_bool(bool) { return 6; }
int choose_bool(int) { return 7; }
int choose_bool(double) { return 8; }
int address(void *) { return 9; }
int address(bool) { return 10; }
int reference(const bool &) { return 11; }
int reference(int) { return 12; }
int rvalue(bool &&) { return 13; }
int rvalue(double) { return 14; }
int zero(const char *) { return 15; }
int zero(bool) { return 16; }
struct Exact {
  int pick(int *, int) { return 17; }
  int pick(int *, int, bool = false) { return 18; }
};
void function() {}

int main() {
  int value = 1;
  int *pointer = &value;
  int *null_pointer = 0;
  if (node("id", "format", 3) != 2) return 1;
  if (node((void *)0, "format", 3) != 3) return 2;
  if (choose(7) != 4 || choose("text") != 5) return 3;
  if (choose_bool(pointer) != 6 || choose_bool(null_pointer) != 6) return 4;
  if (address(pointer) != 9) return 5;
  if (reference(pointer) != 11 || reference(null_pointer) != 11) return 6;
  if (rvalue(pointer) != 13 || rvalue(null_pointer) != 13) return 7;
  if (zero((char)0) != 16 || zero('\0') != 16) return 8;
  Exact exact;
  if (exact.pick(pointer, 1) != 17) return 9;
  if (choose(&function) != 5) return 10;
  return 0;
}
