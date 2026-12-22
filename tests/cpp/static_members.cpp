// A static data member declared inside its class and *defined* out of line
// ([class.static.data]): int Base::value = 3;, int Count::live; with no
// initializer, and a nested class's static member Outer::Nested::value.
extern "C" int printf(const char*, ...);

struct Base { static int value; };
int Base::value = 3;

struct Count { static int live; };
int Count::live;

struct Outer {
  struct Nested { static int value; };
};
int Outer::Nested::value = 23;

int main() {
  printf("%d %d %d\n", Base::value, Count::live, Outer::Nested::value);
  Base::value = 9;
  printf("%d\n", Base::value);
  return 0;
}
