// A *constructor* template: `template <class U> C(U x)` is a constructor whose
// declarator-id is the class's own name, so the parameter list is deduced and
// replayed per argument list exactly as a member function template is - and a
// constructor that carries a member-initializer list replays it, and the body,
// on the instance.
extern "C" int printf(const char*, ...);

template <class T>
struct Box {
  T v;
  Box() : v(0) {}
  template <class U> Box(U x) : v((T)x) {}
};

// The shape a container's iterator-pair constructor has: one template
// parameter deduced from *both* arguments.
template <class T>
struct Bag {
  int n;
  Bag() : n(0) {}
  template <class It> Bag(It first, It last) : n(0) {
    for (; first != last; ++first) ++n;
  }
};

int main() {
  Box<int> a('A');
  Box<long> b(3);
  const char* s = "abcd";
  Bag<char> bag(s, s + 4);
  printf("%d %d %d\n", (int)a.v, (int)b.v, bag.n);
  return 0;
}
