// A template used as a member of its own type argument is complete when it
// stores pointers to T.  Its layout must not wait for T merely because T is
// still being defined; doing so makes the member empty and overlaps later
// locals with its constructor writes.
#include <cstdio>

template <typename T>
struct NodeList {
  T *data;
  long size;
  long capacity;
};

struct Block {
  int id;
  NodeList<Block> children;
};

static Block block;

int main() {
  block.id = 7;
  block.children.data = &block;
  int bytes = (int)sizeof(Block);
  int linked = block.children.data == &block;
  printf("%d %d\n", bytes, linked);
  return bytes == 24 && linked ? 0 : 1;
}
