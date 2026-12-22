// An unqualified call to a member function - `sum()` written inside another
// member - must pass `this` explicitly.  It used to rely on the callee still
// holding the caller's RCX, which breaks as soon as anything else runs first.
extern "C" int printf(const char*, ...);

int bump(int v) { return v + 1; }

struct Vec {
  int x, y;
  Vec(int a, int b) { x = a; y = b; }
  int sum() const { return x + y; }
  int scaled(int k) const { return sum() * k; }
  // The call comes after another call, so RCX no longer holds `this`.
  int after(int k) const { return bump(k) + sum(); }
  int chain() const { return scaled(2) + after(9); }
};

struct Node {
  int value;
  Node* next;
  int tail() const { return next->value + value; }
};

int main() {
  Vec v(3, 4);
  Node a;
  Node c;
  a.value = 10;
  a.next = &c;
  c.value = 20;

  printf("%d %d %d %d\n", v.sum(), v.scaled(2), v.after(9), v.chain());
  printf("%d\n", a.tail());
  return v.chain();
}
