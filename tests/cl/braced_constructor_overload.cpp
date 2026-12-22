struct Vec2 {
  float x, y;
  Vec2(float x_, float y_) : x(x_), y(y_) {}
};

struct Influence {
  int value;
};

struct Fragment {
  Fragment() = default;
  Fragment(Vec2 position, long index) : value(1) {}
  Fragment(Vec2 position, const Influence &influence) : value(2) {}
  int value;
};

Fragment Make(float x, const Influence &influence) {
  Fragment result({x, x}, influence);
  return result;
}

int main() {
  Influence influence = {0};
  return Make(1.0f, influence).value == 2 ? 0 : 1;
}
