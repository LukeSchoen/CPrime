// A class temporary must rank its constructor overloads, not take the first
// constructor with the right argument count.  Assignment from a source type
// reaches the target class's assignment through the converting constructor.
#include <cstdio>

struct Text {
  int value;
};

struct Path {
  int value;
  Path(const char *) : value(1) {}
  Path(const Text &text) : value(text.value) {}
  Path Resolve() const { return *this; }
};

struct Pair {
  int x;
  int y;
  Pair(int value) : x(value), y(value) {}
};

int main() {
  Text text = {5};
  Path path = Path(text).Resolve();
  Pair pair(1);
  pair = 7;
  printf("%d %d %d\n", path.value, pair.x, pair.y);
  return path.value == 5 && pair.x == 7 && pair.y == 7 ? 0 : 1;
}
