struct Item {
  int value;
};

template <class T>
struct RefBox {
  T&& item;
};

template <class T>
RefBox(T&&) -> RefBox<T&&>;

static int read_lvalue(RefBox<Item&> box) { return box.item.value; }
static int read_rvalue(RefBox<Item&&> box) { return box.item.value; }

int main() {
  Item item = {3};
  RefBox first(item);
  first.item.value = 7;
  if (item.value != 7) return 1;
  if (read_lvalue(RefBox(item)) != 7) return 2;
  if (read_rvalue(RefBox(Item{9})) != 9) return 3;
  return 0;
}
