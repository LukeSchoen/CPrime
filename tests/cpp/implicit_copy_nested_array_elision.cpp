static int copies;

struct Element {
  int value;
  Element() : value(0) {}
  Element(const Element& other) : value(other.value) { ++copies; }
};

struct Grid { Element cells[2][3]; };

int main() {
  Grid source;
  Grid copy = Grid(source);
  return copies != 6;
}
