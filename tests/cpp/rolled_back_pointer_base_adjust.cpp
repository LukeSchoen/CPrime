// A direct constructor argument that adjusts a derived pointer to a secondary
// base is first parsed speculatively for the implicit-copy path.  Rolling that
// probe back must discard its null-check branch as well as its bytes; otherwise
// the branch fixup overwrites the real argument code and faults at run time.
#include <cstdio>

struct Node {
  Node *parent;
  int marker;
};

struct Allocator {
  int marker;
};

struct Document : Node, Allocator {
  Document(Allocator *source) : Allocator(*source) {}
};

struct Parser {
  Allocator *allocator;
  Parser(Allocator *source) : allocator(source) {}
};

static int parse(Document *document) {
  Parser parser(static_cast<Allocator *>(document));
  return parser.allocator == static_cast<Allocator *>(document)
      && parser.allocator->marker == 73;
}

int main() {
  Allocator allocator = {73};
  Document document(&allocator);
  int parsed = parse(&document);
  printf("%d\n", parsed);
  return parsed ? 0 : 1;
}
