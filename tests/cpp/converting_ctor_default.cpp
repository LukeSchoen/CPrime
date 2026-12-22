// A converting constructor may use trailing defaults.  Conversion discovery
// accepts it with one argument, and the emitted constructor call evaluates the
// defaults instead of leaving the trailing parameter register unset.
extern "C" int printf(const char*, ...);

struct Pair {
  int x;
  int y;
  Pair(int a, int b) : x(a), y(b) {}
};

struct Triple {
  int x;
  int y;
  int z;
  Triple(const Pair& pair, int depth = 7)
      : x(pair.x), y(pair.y), z(depth) {}
};

int sum(const Triple& value) { return value.x + value.y + value.z; }

int main() {
  Pair pair(2, 3);
  printf("%d\n", sum(pair));
  return 0;
}
