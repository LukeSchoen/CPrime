// C++20 designated initializers are out of set: a located diagnostic.
struct Point {
  int x;
  int y;
};

int main() {
  Point p{.x = 1, .y = 2};
  return p.x;
}
