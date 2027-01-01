namespace Source {
  namespace Inner { int value = 7; }
}

namespace Outer {
  namespace Nested = ::Source::Inner;
}

int main() { return Outer::Nested::value == 7 ? 0 : 1; }
