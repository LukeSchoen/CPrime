int alive;
int copies;
int moves;

struct Value {
  int value;
  Value(int n) : value(n) { ++alive; }
  Value(const Value& other) : value(other.value) { ++alive; ++copies; }
  Value(Value&& other) : value(other.value) { ++alive; ++moves; }
  ~Value() { --alive; }
};

struct Holder {
  Value member;
  Holder(int n) : member(n) {}
  Value get() const { return member; }
  Value choose(const Holder& other, bool first) const {
    return first ? other.get() : member;
  }
};

int main() {
  Holder source(7), other(13);
  {
    Value selected = source.choose(other, false);
    if (selected.value != 7 || alive != 3) return 1;
  }
  if (alive != 2 || copies != 1 || moves != 0) return 2;
  {
    const Value& selected = source.choose(other, false);
    if (selected.value != 7 || alive != 3) return 3;
  }
  return alive != 2 || copies != 2 || moves != 0;
}
