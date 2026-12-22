// Unnamed template parameters: 	emplate <class, class T>, 	emplate <bool,
// class T>, 	emplate <class T, class = int> and an unnamed pack
// 	emplate <class...>.  A parameter with no name is still bound by position.
extern "C" int printf(const char*, ...);

template<bool, class T> struct Enable { typedef T type; };
template<class, class T> struct Second { T v; };
template<class T, class = int> struct Cell { T x; };
template<class...> struct Marker { int v; };

int main() {
  Enable<true, int>::type a = 3;
  Second<char, long> b;
  b.v = 5;
  Cell<double> c;
  c.x = 2.0;
  Marker<int, char> d;
  d.v = 7;
  printf("%d %d %d %d\n", a, (int)b.v, (int)c.x, d.v);
  return 0;
}
