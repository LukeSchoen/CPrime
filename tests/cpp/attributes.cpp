// Standard attributes (`[[...]]`) and the GNU `__attribute__((...))` spelling
// are accepted on a declaration, a class member and a statement.  A compiler
// that emits no warnings gives them their only observable effect by ignoring
// them, so the program behaves as if they were not written.
extern "C" int printf(const char*, ...);

[[deprecated("use answered instead")]] int legacy();

[[nodiscard]] int answered() { return 42; }

struct Tagged {
  [[maybe_unused]] int tag;
  int value;
};

__attribute__((unused)) static int helper(int x) { return x + 1; }

int classify(int x) {
  switch (x) {
    case 1: return 10;
    [[fallthrough]];
    case 2: return 20;
    default: return 0;
  }
}

int main() {
  [[maybe_unused]] int local = answered();
  Tagged t;
  t.tag = helper(1);
  t.value = classify(2);
  printf("%d %d %d\n", local, t.tag, t.value);
  return 0;
}
