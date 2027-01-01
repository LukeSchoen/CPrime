struct Point {
  int x, y;
  Point(int a, int b) : x(a), y(b) {}
};

struct Box {
  Point value;
  Box(Point v) : value(v) {}
};

struct W {
  explicit W(int* p) : pointer(p) {}
  int* pointer;
};

W global(W(new int()));

int main() {
  int x = 2, y = 5;
  Box box(Point(x, y));
  W local(W(new int()));
  return box.value.x == 2 && box.value.y == 5
      && global.pointer != 0 && local.pointer != 0 ? 0 : 1;
}
