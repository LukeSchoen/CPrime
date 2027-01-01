struct Owner {
  struct Item { int value; };
  int Item;
  union Part { int member; };
};

template<class T> int read() {
  struct T::Item item{};
  union T::Part part{};
  item.value = 3;
  part.member = 4;
  return item.value + part.member;
}

int main() { return read<Owner>() == 7 ? 0 : 1; }
