// The assembly gate lowers this to text, reassembles the text, links the
// object, and checks that the executable still behaves the same way.
#include <cstdio>

static int twice(int value) {
  return value * 2;
}

int main() {
  const int answer = twice(18) + 1;
  std::printf("asm %d\n", answer);
  return answer == 37 ? 0 : 1;
}
