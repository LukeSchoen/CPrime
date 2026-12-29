// CPrime's Size()/operator[] range-for fallback for containers that do not
// expose begin()/end().  The const owner path selects the const subscript.
struct Item {
  int value;
};

struct Items {
  Item data[3];
  int Size() const { return 3; }
  Item &operator[](int index) { return data[index]; }
  const Item &operator[](int index) const { return data[index]; }
};

template <class T>
struct Box {
  T data[3];
  int Size() const { return 3; }
  T &operator[](int index) { return data[index]; }
  const T &operator[](int index) const { return data[index]; }
};

struct Owner {
  Items items;
  int Sum() const;
};

int Owner::Sum() const {
  int total = 0;
  for (const Item &item : items)
    total += item.value;
  return total;
}

int main() {
  Owner owner;
  owner.items.data[0].value = 1;
  owner.items.data[1].value = 2;
  owner.items.data[2].value = 3;
  if (0) {
    return 10;
  } else for (Item &item : owner.items) item.value++;
  if (owner.Sum() != 9) return 11;

  Box<int> box;
  box.data[0] = 4;
  box.data[1] = 5;
  box.data[2] = 6;
  for (auto &value : box) value++;
  return box.data[0] == 5 && box.data[1] == 6 && box.data[2] == 7 ? 0 : 12;
}
