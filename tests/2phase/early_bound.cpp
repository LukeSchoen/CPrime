// Two-phase lookup, half one: a name a template uses that does not depend on a
// template parameter is bound where the template is *defined*.  `pick(char)` is
// declared after the template, so the call inside it - `pick('a')`, whose
// argument is not dependent - never sees it and calls `pick(int)`.  A compiler
// that deferred the lookup to instantiation would find `pick(char)`, an exact
// match, and print "char".
extern "C" int printf(const char*, ...);

static void pick(int) { printf("int\n"); }

template <class T>
void use(T) { pick('a'); }

static void pick(char) { printf("char\n"); }

int main() {
  use(0);
  use(1.5);
  return 0;
}
