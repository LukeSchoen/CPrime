namespace shapes {
typedef struct { int value; } Item;
int pointed(const Item* item) { return item->value; }

template <typename T> int find(T) { return 5; }
template <typename T> struct Base {};
struct Derived {
  template <typename T> struct Nested : Base<T> {};
};
}

template <template <typename> class TemplateClass> struct Holder {};

struct Global {
  int operator+() const { return 9; }
};

int main() {
  shapes::Item item = { 4 };
  Holder<shapes::Derived::Nested> holder;
  return pointed(&item) == 4 && find(holder) == 5 && +Global() == 9 ? 0 : 1;
}
