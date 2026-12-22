// The C++ subset that rests on the same machinery as C: classes, member
// functions, this, namespaces and overloaded free functions.
struct Vec {
  int x, y;
  int sum() const { return x + y; }
  void set(int a, int b) { x = a; y = b; }
  int scaled(int k) { return sum() * k; }
};

namespace geo {
  struct Box {
    int w, h;
    int area() const { return w * h; }
  };
  int twice(int v) { return v * 2; }
}

struct Node {
  int value;
  Node* next;
};

int main() {
  Vec v;
  v.set(3, 4);
  geo::Box b;
  b.w = 5;
  b.h = 6;

  Node a;
  Node c;
  a.value = 10;
  a.next = &c;
  c.value = 20;
  c.next = 0;

  int total = v.sum() + v.scaled(2) + b.area() + geo::twice(7);
  total += a.value + a.next->value;
  return total % 251;
}
