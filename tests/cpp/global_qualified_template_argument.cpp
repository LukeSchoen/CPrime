struct Item { int value; };
template<class T>
struct Tag {
  static constexpr int size = sizeof(T);
};

Tag<::Item> value;
static_assert(Tag<::Item>::size == sizeof(Item), "global-qualified template argument");

int main() { return value.size != sizeof(Item); }
