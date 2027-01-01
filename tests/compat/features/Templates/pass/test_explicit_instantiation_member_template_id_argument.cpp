// EXPECT_EXIT: 0
template<typename T> struct V { T x; };
template<typename T> struct S { T a; int good() { return a.x + 1; } };
template int S<V<int> >::good();
int main() {
  S<V<int> > s;
  s.a.x = 41;
  return s.good() != 42;
}
