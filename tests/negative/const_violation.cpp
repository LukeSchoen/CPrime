// Calling a member that is not const on a const object is rejected, as the
// cv-qualification row of the overload table requires (G3.3).
struct Counter {
  int v;
  Counter() { v = 0; }
  int add(int k) { v = v + k; return v; }
};

int probe(const Counter& c) { return c.add(1); }

int main() {
  Counter a;
  return probe(a);
}
