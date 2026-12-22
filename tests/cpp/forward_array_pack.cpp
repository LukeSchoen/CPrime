// A forwarding pack whose elements are a scalar and array types.  The array
// must keep its extent while `Args` is substituted into
// `remove_reference<Args>::type&`, then decay only when the selected constructor
// takes a pointer or a reference-to-array.
#include <cstdio>

template <typename T>
struct RemoveReference {
  using type = T;
};

template <typename T>
struct RemoveReference<T&> {
  using type = T;
};

template <typename T>
struct RemoveReference<T&&> {
  using type = T;
};

template <typename T>
T&& ForwardTo(typename RemoveReference<T>::type& value) {
  return static_cast<T&&>(value);
}

template <typename T>
T&& ForwardTo(typename RemoveReference<T>::type&& value) {
  return static_cast<T&&>(value);
}

template <typename T, typename... Args>
void Construct(T* target, Args&&... args) {
  new (target) T(ForwardTo<Args>(args)...);
}

struct Text {
  Text(int rank, const char* text) : rank(rank), value(text[0]) {}
  int rank;
  char value;
};

struct Bytes {
  explicit Bytes(const char (&bytes)[4]) : value(bytes[2]) {}
  char value;
};

int main() {
  alignas(Text) unsigned char textStorage[sizeof(Text)];
  Construct((Text*)textStorage, 7, "ok");

  char bytes[4] = {'a', 'b', 'c', 0};
  alignas(Bytes) unsigned char bytesStorage[sizeof(Bytes)];
  Construct((Bytes*)bytesStorage, bytes);

  Text* text = (Text*)textStorage;
  Bytes* value = (Bytes*)bytesStorage;
  std::printf("%d %c %c\n", text->rank, text->value, value->value);
  return text->rank == 7 && text->value == 'o' && value->value == 'c' ? 0 : 1;
}
