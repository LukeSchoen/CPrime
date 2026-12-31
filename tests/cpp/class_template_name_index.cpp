// Class-template lookup must ignore interleaved function and value templates
// while preserving the newest declaration order.
extern "C" int printf(const char*, ...);

template <class T> T id00(T v) { return v + 0; }
template <class T> T id01(T v) { return v + 1; }
template <class T> T id02(T v) { return v + 2; }
template <class T> T id03(T v) { return v + 3; }
template <class T> T id04(T v) { return v + 4; }
template <class T> T id05(T v) { return v + 5; }
template <class T> T id06(T v) { return v + 6; }
template <class T> T id07(T v) { return v + 7; }
template <class T> T id08(T v) { return v + 8; }
template <class T> T id09(T v) { return v + 9; }
template <class T> T id10(T v) { return v + 10; }
template <class T> T id11(T v) { return v + 11; }
template <class T> T id12(T v) { return v + 12; }
template <class T> T id13(T v) { return v + 13; }
template <class T> T id14(T v) { return v + 14; }
template <class T> T id15(T v) { return v + 15; }

template <class T> struct Cell { T value; };
namespace layout {
template <class T> struct Pair { T left; T right; };
}

template <class T> T combine(T a, T b) {
  return id03(a) + id07(b);
}

int main() {
  Cell<int> c;
  c.value = id01(4);
  layout::Pair<int> p;
  p.left = combine(c.value, id15(2));
  p.right = id12(8);
  printf("%d %d\n", p.left, p.right);
  return 0;
}
