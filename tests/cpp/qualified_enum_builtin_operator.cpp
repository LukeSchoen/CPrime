enum class Mode { off = 0, on = 1 };
struct Box {
  Box(Mode) {}
};
bool operator==(Mode, const Box &) { return false; }

enum Legacy { legacy_zero = 0 };
bool operator==(Legacy, int) { return false; }

enum class Exact { value = 0 };
bool operator==(Exact, Exact) { return false; }

int main() {
  if (!(Mode::off == Mode::off)) return 1;
  if (Mode::off != Mode::off) return 2;
  if (legacy_zero != legacy_zero) return 3;
  if (Exact::value == Exact::value) return 4;
  return 0;
}
