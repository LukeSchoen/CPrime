// A namespace can qualify its own type while the namespace body is still open.
#include <cstdio>

namespace SL {
namespace Input_Lite {
enum KeyCodes : unsigned char {
  KEY_A = 4
};
int Decode(Input_Lite::KeyCodes code) {
  return (int)code;
}
}
}

int main() {
  const int value = SL::Input_Lite::Decode(SL::Input_Lite::KEY_A);
  std::printf("%d\n", value);
  return value == 4 ? 0 : 1;
}
