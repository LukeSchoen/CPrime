// Only a *null pointer constant* converts to a pointer ([conv.ptr]/1).  Every
// shape here is rejected by CPrime with `cannot convert 'int' to 'void *'`, and
// this compiler used to accept all of them - the integer was left in the pointer
// (probes `build/ip1.cpp`, `n3`, `n7`, `m1`-`m4`, `o1`, `o4`).
struct Value { int member; };

int main() {
  void *first = 5;
  int *second = 5;
  char *third = '\0';         // a char literal is not a null pointer constant
  int Value::*fourth = 1;     // a member pointer is not an integer's to hold
  double *fifth = 1.0;
  bool *sixth = true;
  (void)first; (void)second; (void)third; (void)fourth; (void)fifth; (void)sixth;
  return 0;
}
