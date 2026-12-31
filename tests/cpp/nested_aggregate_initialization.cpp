// Brace elision reaches into nested aggregates, while a class with its own
// constructors still receives its constructor expression as one aggregate
// element.  A prvalue Atom selects the forwarding PushBack overload.
#include <cstdio>

struct Vec {
  float x, y, z;
  Vec(float a, float b, float c) : x(a), y(b), z(c) {}
};

struct Atom {
  Vec pos;
  Vec vel;
};

template <class T>
struct List {
  int PushBack(T&&) { return 1; }
  int PushBack(const T&) { return 2; }
  int PushBack(const List<T>&) { return 3; }
  int PushBack(T*, long long = 1) { return 4; }
};

struct Inner {
  int first;
  int second;
};

struct Outer {
  Inner inner;
  int last;
};

struct PairValue {
  int first, second;
  PairValue(int a, int b) : first(a), second(b) {}
};

PairValue pick_pair(int flag) {
  return {flag ? 7 : 0, flag ? 8 : 9,};
}

static int first_character(const char *text) {
  return text ? text[0] : 0;
}

int main() {
  Outer outer = {11, 12, 13};
  Atom atom{Vec{4, 5, 6}, Vec{7, 8, 9}};
  List<Atom> list;
  int chosen = list.PushBack(Atom{Vec{1, 2, 3}, Vec{4, 5, 6}});
  PairValue pair = pick_pair(1);
  char left_text[] = "alpha";
  char right_text[] = "beta";
  int selected_character = first_character(1 ? left_text : right_text);
  printf("%d %d %d %d %d %d %d %d %d %d %d %d\n",
         outer.inner.first, outer.inner.second, outer.last,
         (int)atom.pos.x, (int)atom.pos.z, (int)atom.vel.y, (int)atom.vel.z,
         chosen, list.PushBack(atom), pair.first, pair.second, selected_character);
  return outer.inner.first == 11 && outer.inner.second == 12 && outer.last == 13
      && atom.pos.x == 4 && atom.pos.z == 6 && atom.vel.y == 8 && atom.vel.z == 9
      && chosen == 1 && list.PushBack(atom) == 2
      && pair.first == 7 && pair.second == 8
      && selected_character == 'a' ? 0 : 1;
}
