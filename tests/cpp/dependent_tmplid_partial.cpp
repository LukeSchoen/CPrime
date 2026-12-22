// A partial specialization whose *pattern* names a dependent template-id:
// `template <class C, class T, class A> struct hash<basic_string<C, T, A> >`.
// The nested template-id inside the pattern is a dependent instance, so
// deduction matches its arguments pairwise, and the partial's body replays in
// the partial's own definition-time scope - which is why it can name a type
// (`basic_string`, `Wrap`) declared after the primary (`hash`, `Tag`) but before
// the partial.
#include <functional>
#include <string>
#include <cstdio>

// The primary is declared first, and the pattern's nested template-id is
// declared *after* it: the shape that used to lose `Wrap` in the replay.
template <class T> struct Tag;
template <class A, class B> struct Wrap { A a; B b; };

template <class A, class B>
struct Tag<Wrap<A, B> > {
  int both() const { return 1; }
};

int main() {
  // The shipped `std::hash` now uses the standard's single partial over
  // `basic_string`, so all four typedefs answer through one specialization.
  std::hash<std::string> hs;
  std::hash<std::wstring> hw;
  std::string s("abc");
  std::wstring w(L"abc");
  std::printf("%d %d %d\n", (int)(hs(s) == hs(s)),
              (int)(hs(std::string("a")) != hs(std::string("b"))),
              (int)(hw(w) == hw(w)));

  Tag<Wrap<int, long> > t;
  std::printf("%d\n", t.both());
  return 0;
}
