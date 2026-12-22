// Nested type names: a nested class, a nested enum (its tag and its
// enumerators), and a nested typedef, each named through the enclosing class
// after the class body has closed.  A nested type name takes no storage, so the
// enclosing class's size counts only its data members.
extern "C" int printf(const char*, ...);

struct Outer {
  struct Inner { int v; };
  enum Color { Red = 1, Green = 2 };
  typedef int Alias;
  int data;
};

int main() {
  Outer::Inner in;
  in.v = 21;
  Outer::Color c = Outer::Green;
  Outer::Alias n = 30;
  Outer o;
  o.data = 12;
  printf("%d %d %d %d\n", in.v, (int)c, (int)n, o.data);
  printf("%d\n", (int)sizeof(Outer));
  return 0;
}
