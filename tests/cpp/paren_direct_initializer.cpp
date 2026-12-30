// A parenthesised *value* after a declarator name is a direct-initializer, not a
// parameter list.  cpc accepts `int number(9);` at file scope and
// `const char* text("tiny");` in a body; cprime refused both at the parameter
// list until the suffix learned to leave the `(` alone (the rule is at
// `cprime_paren_cannot_be_params` in src/cprime_parse.h).  The controls beside them -
// a prototype, a function-typed declarator and a class-typed object - must keep
// their meaning, which is what `declared` and `wrapped` are for.  The golden is
// recorded from cprime and `-Gate goldens` proves it against cpc.
#include <cstdio>

int seed = 7;
int number(9);
int* pointer(&seed);
const char* greeting("hi");

struct Pointer {
  int* p;
  explicit Pointer(int* q) : p(q) {}
};
Pointer wrapped(&number);

int twice(int value) { return value * 2; }
int declared(int value);

int main() {
  int local(41);
  int* alias(&seed);
  const char* text("tiny");
  int copied(twice(3));
  int declared(int value);          // a prototype inside a body: still a declaration
  int ok = 0;
  ok += (number == 9 && *pointer == 7 && greeting[0] == 'h');
  ok += (wrapped.p == &number);
  ok += (local == 41 && *alias == 7 && text[0] == 't' && copied == 6);
  ok += (declared(5) == 6);
  std::printf("%d %d %d %d %d\n", number, *pointer, *alias, copied, declared(5));
  return ok == 4 ? 0 : 1;
}

int declared(int value) { return value + 1; }
