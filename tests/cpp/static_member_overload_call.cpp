// An unqualified call inside a static member must see a static overload even
// when a same-name instance overload was declared first.  Declaration order
// alone used to reject the call before overload resolution could filter the
// receiver-taking arm.
#include <cstdio>

struct Walls {
  bool IsWall(int) {
    return false;
  }
  static bool IsWall(unsigned) {
    return true;
  }
  static bool IsBlocker(unsigned value) {
    return IsWall(value);
  }
};

int main() {
  const bool blocked = Walls::IsBlocker(7);
  std::printf("%d\n", blocked ? 1 : 0);
  return blocked ? 0 : 1;
}
