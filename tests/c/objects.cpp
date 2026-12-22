// Construction and destruction: the object-lifetime machine, at its first
// size.
extern "C" int printf(const char*, ...);

struct Counter {
  int value;
  Counter() { value = 1; }
  Counter(int start) { value = start; }
  ~Counter() { printf("~%d\n", value); }
  int bump(int by) { value += by; return value; }
};

struct Node {
  int id;
  Node(int i) { id = i; }
  ~Node() { printf("node %d done\n", id); }
};

int main() {
  Counter a;
  Counter b(10);
  printf("a=%d b=%d\n", a.value, b.value);
  printf("bump=%d\n", b.bump(5));
  Node* n = new Node(7);
  printf("node=%d\n", n->id);
  delete n;
  return a.value + b.value;
}
