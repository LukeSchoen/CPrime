template <typename T>
struct List {
  T *data;
};

struct Owner {
  struct Item {
    int value;
  };

  static void Consume(List<Item> *items) {}

  struct Nested {
    static void Consume(List<Item> *items);
  };
};

void Owner::Nested::Consume(List<Item> *items) {
  (void)items;
}

int main() {
  return 0;
}
