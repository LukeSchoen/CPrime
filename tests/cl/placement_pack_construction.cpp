template<typename T> struct RemoveReference { typedef T type; };
template<typename T> struct RemoveReference<T &> { typedef T type; };
template<typename T> struct RemoveReference<T &&> { typedef T type; };

template<typename T>
T &&ForwardTo(typename RemoveReference<T>::type &value) {
  return static_cast<T &&>(value);
}
template<typename T>
T &&ForwardTo(typename RemoveReference<T>::type &&value) {
  return static_cast<T &&>(value);
}
#define Forward(type, value) ForwardTo<type>(value)

template<typename T, typename... Args>
void Construct(T *target, Args &&...args) {
  new(target) T(Forward(Args, args)...);
}

static int copies;
static int moves;

struct Member {
  Member() : value(0) {}
  explicit Member(int v) : value(v) {}
  Member(const Member &other) : value(other.value) { copies++; }
  Member(Member &&other) : value(other.value) {
    other.value = 0;
    moves++;
  }
  int value;
};

struct Item {
  Item() = default;
  explicit Item(int value) : member(value) {}
  Member member;
};

int main() {
  alignas(Item) unsigned char emptyStorage[sizeof(Item)];
  Construct((Item *)emptyStorage);
  if (((Item *)emptyStorage)->member.value != 0) return 1;

  Item source(42);
  alignas(Item) unsigned char copyStorage[sizeof(Item)];
  Construct((Item *)copyStorage, source);
  if (((Item *)copyStorage)->member.value != 42 || copies != 1) return 2;

  alignas(Item) unsigned char moveStorage[sizeof(Item)];
  Construct((Item *)moveStorage, ForwardTo<Item>(source));
  if (((Item *)moveStorage)->member.value != 42 || moves != 1) return 3;

  int scalar = 9;
  Construct(&scalar);
  return scalar == 0 ? 0 : 4;
}
