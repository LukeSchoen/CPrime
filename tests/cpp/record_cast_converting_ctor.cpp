// An explicit record-to-record cast must call the destination class's
// converting constructor. Relabelling the source bytes read the two halves of
// each double as ints instead of converting the elements.
#include <cstdio>

template <typename T>
struct Vec {
  T x;
  T y;
  Vec(T xValue, T yValue) : x(xValue), y(yValue) {}
  template <typename U>
  explicit Vec(const Vec<U> value) : x((T)value.x), y((T)value.y) {}
};

struct Holder {
  Vec<double> Position() const { return Vec<double>(512.0, 1024.0); }
};

int main() {
  Holder holder;
  Vec<int> position = (Vec<int>)holder.Position();
  std::printf("%d %d\n", position.x, position.y);
  return 0;
}
