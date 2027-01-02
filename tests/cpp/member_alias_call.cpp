#include <cstdlib>

struct MemberAlias {
  int value;
  MemberAlias(int seed) : value(seed) {}
  ~MemberAlias(int* total) { *total += value; }
};

void MemberAlias_constructor(MemberAlias* self, int seed);
void MemberAlias_destructor(MemberAlias* self, int* total);

int main() {
  MemberAlias* object = static_cast<MemberAlias*>(std::malloc(sizeof(MemberAlias)));
  if (!object) return 1;
  int total = 0;
  MemberAlias_constructor(object, 7);
  MemberAlias_destructor(object, &total);
  std::free(object);
  return total == 7 ? 0 : 2;
}
