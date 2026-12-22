// An argument's own conversions, in the two spellings a call needs: an *array*
// decays to a pointer-to-element (`f("literal")`, `f(buf)` for a `char[]`
// parameter list), and a value that is not a class reaches a class parameter
// through the class's converting constructor - `f("lit")` and `f(3)` for
// `const Text&` and by-value parameters alike ([over.best.ics], the
// user-defined conversion sequence, ranked as `user`).
extern "C" int printf(const char*, ...);

int first(const char* s) { return (int)s[0]; }

struct Text {
  int code;
  Text(int v) : code(v) {}
  Text(const char* s) : code((int)s[0]) {}
};

int by_value(Text t) { return t.code; }
int by_ref(const Text& t) { return t.code; }

int main() {
  char buf[3] = {'z', 'q', 0};
  Text held(7);
  printf("%d %d %d %d %d %d %d\n", first("abc"), first(buf),
         by_value("abc"), by_ref("abc"), by_value(3), by_ref(3),
         by_value(held) + by_ref(held));
  return 0;
}
