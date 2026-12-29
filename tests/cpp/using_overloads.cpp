// A using-directive or using-declaration imports the complete overload set,
// not merely the first declaration carrying the name.
namespace First {
  int pick(int) { return 1; }
}
namespace Second {
  int pick(char *) { return 2; }
}
namespace Combined {
  using namespace First;
  using namespace Second;
}

namespace Imported {
  int read(double) { return 3; }
  int read(char *) { return 5; }
}
namespace Mixed {
  int read(int) { return 7; }
  using Imported::read;
  int read(float) { return 9; }
}

namespace Outer {
  namespace Inner {
    int value = 5;
  }
  using namespace Inner;
}
namespace Alias = Outer;

int main() {
  char byte = 0;
  if (Combined::pick(3) != 1) return 1;
  if (Combined::pick(&byte) != 2) return 2;
  if (Mixed::read(1) != 7) return 3;
  if (Mixed::read(1.0) != 3) return 4;
  if (Mixed::read(&byte) != 5) return 5;
  if (Mixed::read(1.0f) != 9) return 6;
  if (Alias::value != 5) return 7;
  return 0;
}
