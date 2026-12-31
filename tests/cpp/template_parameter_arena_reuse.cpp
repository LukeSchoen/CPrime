// Nested template environments repeatedly validate their parameter spellings;
// the arenas and the recent-chunk fast path must not change which names bind.
extern "C" int printf(const char*, ...);

template <class T, int N> struct Ring {
  T at;
  int size() const { return N; }
};

template <class T> struct Outer {
  template <class U> struct Inner {
    U value;
    U echo(U x) { return x; }
  };
};

template <class T> T keep(T value) { return value; }

int main() {
  Outer<int>::Inner<int> x;
  x.value = 7;
  Ring<char, 5> r;
  r.at = 'A';
  printf("%d %c %d %d\n", x.echo(x.value), r.at, r.size(), keep(9));
  return 0;
}
