int copies;
struct Copyable {
  int value;
  explicit Copyable(int input) : value(input) {}
  explicit Copyable(const Copyable& other) : value(other.value + 1) { ++copies; }
};

int main() {
  Copyable source(19);
  auto [direct](source);
  auto [listed]{source};
  return direct == 20 && listed == 20 && copies == 2 ? 0 : 1;
}
