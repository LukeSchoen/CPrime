int alive;

struct MoveOnly {
  int value;
  explicit MoveOnly(int v) : value(v) { ++alive; }
  MoveOnly(MoveOnly&& other) : value(other.value) {
    other.value = 0;
    ++alive;
  }
  MoveOnly(const MoveOnly&) = delete;
  ~MoveOnly() { --alive; }
};

MoveOnly make() {
  MoveOnly value(7);
  return (value);
}

int main() {
  MoveOnly result = make();
  if (result.value != 7 || alive != 1) return 1;
  return 0;
}
