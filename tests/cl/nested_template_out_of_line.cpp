template <class T>
class List {
public:
  List() {}
};

template <class T>
class Vec {
public:
  Vec() {}
};

class Item {
public:
  List<Vec<int>> Get() const;
};

List<Vec<int>> Item::Get() const {
  return List<Vec<int>>();
}

int main() {
  Item item;
  item.Get();
  return 0;
}
