#include <initializer_list>
#include <new>

struct Pair {
  int sum;
  Pair(std::initializer_list<int> values) : sum(0) {
    for (const int* p = values.begin(); p != values.end(); ++p) sum += *p;
  }
};

static int additions;
struct Added {
  int value;
  Added() : value(0) {}
  ~Added() { ++additions; }
};

alignas(Added) unsigned char storage[sizeof(Added)];

int main() {
  int* values = new (int[3]);
  values[2] = 9;
  if (values[2] != 9) return 1;
  delete[] values;

  Pair pairs[] = {{1, 2}, {3, 4, 5}};
  if (pairs[0].sum != 3 || pairs[1].sum != 12) return 2;

  Pair* placed = new (storage) Pair({6, 7});
  if (placed->sum != 13) return 3;
  placed->~Pair();

  Added* zeroed = new (storage) Added();
  if (zeroed->value != 0) return 4;
  zeroed->~Added();
  return additions == 1 ? 0 : 5;
}
