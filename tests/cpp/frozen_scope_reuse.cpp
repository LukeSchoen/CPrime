// A scope frozen for an earlier template must be rebuilt when later overloads
// or declarations extend the live scope.
extern "C" int printf(const char*, ...);

namespace frozen {
int before(int value) { return value + 1; }
template <class T> T first(T value) { return value + 2; }
int between(int value) { return value + 3; }
template <class T> T second(T value) { return value + 4; }
int after(int value) { return value + 5; }
}

int main() {
  printf("%d %d %d\n", frozen::first(10), frozen::second(20),
         frozen::after(30));
  return 0;
}
