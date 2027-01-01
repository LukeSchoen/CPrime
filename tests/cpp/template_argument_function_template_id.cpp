template <class T>
void initialize(const T&) {}

template <class T>
int twice(T value) {
  return value * 2;
}

template <class Object, void operation(const Object&)>
struct Consumer {
  template <class Value>
  void add(const Value& value) { operation(value); }
};

template <int (*function)(int)>
struct Table {
  static int apply(int value) { return function(value); }
};

int main() {
  Consumer<int, initialize<int> > consumer;
  consumer.add(4);
  return Table<twice<int> >::apply(21) != 42;
}
