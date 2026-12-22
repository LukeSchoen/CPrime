// A dependent call takes the associated-namespace overload at instantiation even
// though the definition point saw only the global one.  `which(long)` is the
// only candidate the definition knows; at instantiation `kind::which(tag)` is an
// exact match and wins.  The int call keeps the global overload, so the same
// template answers both rows from one body.
extern "C" int printf(const char*, ...);

int which(long) { return 2; }

namespace kind {
  struct tag { };
  int which(tag) { return 1; }
}

template <class T>
int classify(T t) { return which(t); }

int main() {
  printf("%d\n", classify(kind::tag()));
  printf("%d\n", classify(0));
  return classify(kind::tag()) + classify(0);
}
