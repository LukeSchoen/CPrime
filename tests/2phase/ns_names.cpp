// A namespace qualifies the storage of what it holds, so a file-scope function
// and a same-named one in each of two namespaces are three distinct functions,
// and the two same-named globals are two distinct objects.  Before this rule a
// program like this one read as "defined twice".
extern "C" int printf(const char*, ...);

int f(int) { return 100; }

namespace a {
  int f(int) { return 200; }
  int v = 21;
}

namespace b {
  int f(int) { return 300; }
  int v = 22;
}

int main() {
  printf("%d %d %d %d\n", f(0), a::f(0), b::f(0), a::v + b::v);
  return f(0) + a::f(0) + b::f(0);
}
