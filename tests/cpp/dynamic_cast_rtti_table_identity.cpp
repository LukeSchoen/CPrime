struct Item { virtual ~Item() {} };
struct Left : Item {};
struct Right : Item {};
struct Both : Left, Right {};
struct Target {};
struct AmbLeft : Target {};
struct AmbRight : Target {};
struct Ambiguous : Item, AmbLeft, AmbRight {};
struct Hidden : Item, private Target {};
template<class T>
struct Typed : Item {};

int main() {
  Both both;
  Left *left = &both;
  Right *right = &both;
  if (dynamic_cast<void *>(left) != &both) return 1;
  if (dynamic_cast<void *>(right) != &both) return 2;
  if (dynamic_cast<Right *>(left) != right) return 3;
  struct Plain : Item {};
  Plain plain;
  Item *item = &plain;
  if (dynamic_cast<Target *>(item)) return 4;
  Ambiguous ambiguous;
  item = &ambiguous;
  if (dynamic_cast<Target *>(item)) return 5;
  Hidden hidden;
  item = &hidden;
  if (dynamic_cast<Target *>(item)) return 6;
  Typed<int> typed;
  item = &typed;
  if (dynamic_cast<Typed<long> *>(item)) return 7;
  if (dynamic_cast<Typed<int> *>(item) != &typed) return 8;
  return 0;
}
