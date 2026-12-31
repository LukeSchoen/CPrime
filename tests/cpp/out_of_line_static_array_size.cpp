// An out-of-line static array member declared with no bound takes its extent
// from the definition's initializer.  Member code reading sizeof(entries) and
// the definition that writes its elements must see that same completed type.
#include <cstdio>

struct Entry {
  const char *name;
};

struct Registry {
  static Entry entries[];

  int count() const {
    return (int)(sizeof(entries) / sizeof(entries[0]));
  }
};

Entry Registry::entries[] = {
  {"alpha"},
  {"beta"},
  {"gamma"}
};

int main() {
  Registry registry;
  int count = registry.count();
  printf("%d %s %s\n", count, registry.entries[0].name, registry.entries[2].name);
  return count == 3 ? 0 : 1;
}
