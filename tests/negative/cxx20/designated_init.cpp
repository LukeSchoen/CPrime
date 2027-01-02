// Designated initializers are accepted as an extension (the GnuExtensions
// corpus requires them), but an unknown member is still a located rejection
// (G3.3, G5.4).
struct Point {
  int x;
  int y;
};

int main() {
  Point p{.x = 1, .z = 2};
  return p.x;
}
