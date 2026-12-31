// Overloaded constructors and methods with the same prefix must receive
// distinct assembler names and still dispatch to the selected overload.
extern "C" int printf(const char*, ...);

struct Overloads {
  int v;
  Overloads() : v(1) {}
  Overloads(int a) : v(a) {}
  Overloads(int a, int b) : v(a + b) {}
  int read() { return v; }
  int read() const { return v + 10; }
  int pick(int x) { return v + x; }
  int pick(int x) const { return v + x + 100; }
};

int main() {
  Overloads a(2);
  Overloads b(3, 4);
  const Overloads& cb = b;
  printf("%d %d %d %d %d %d\n",
         a.v, a.read(), b.read(), a.pick(5), cb.pick(5), cb.read());
  return 0;
}
