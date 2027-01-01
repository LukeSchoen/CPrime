struct Item { int value; };

template<class... T> int relational(T... values) { return (values < ...); }
template<class... T> int assign(T... values) {
  int result = 10;
  return (result -= ... -= values);
}
template<class... T> int member(T... values) { return (values .* ...); }

int main() {
  Item item = {7};
  int Item::* pointer = &Item::value;
  return relational(1, 2) == 1
      && assign(3, 2) == 5
      && member(item, pointer) == 7 ? 0 : 1;
}
