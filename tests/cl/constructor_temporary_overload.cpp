struct Source {
  Source() : value(42) {}
  int value;
};

struct Target {
  Target(const char *) : value(0) {}
  Target(const Source &source) : value(source.value) {}
  int value;
};

struct Delegating {
  Delegating(const char *) : value(7) {}
  Delegating(int) : Delegating("delegated") {}
  int value;
};

struct RankedDefaults {
  RankedDefaults(const Source &source, const char * = "exact")
      : value(source.value + 1) {}
  RankedDefaults(const char * = "converted", const Source &source = Source())
      : value(source.value + 2) {}
  int value;
};

int main() {
  Source source;
  Target target(source);
  if (target.value != 42) return 1;
  Delegating delegating(0);
  if (delegating.value != 7) return 2;
  RankedDefaults ranked(source);
  return ranked.value == 43 ? 0 : 3;
}
