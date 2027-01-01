struct Thing {
  int value;
  Thing() : value(0) {}
  explicit Thing(int v) : value(v) {}
};

namespace nested {
struct Thing {
  int value;
  explicit Thing(int v) : value(v) {}
};
}

int main() {
  Thing* global = new ::Thing(7);
  if (global->value != 7) return 1;
  delete global;
  nested::Thing* local = new nested::Thing(9);
  if (local->value != 9) return 2;
  delete local;
  Thing* empty = new ::Thing();
  if (empty->value != 0) return 3;
  delete empty;
  return 0;
}
