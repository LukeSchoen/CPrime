template <typename T>
struct RemoveReference {
  typedef T type;
};

template <typename T>
struct RemoveReference<T &> {
  typedef T type;
};

template <typename T>
struct RemoveReference<T &&> {
  typedef T type;
};

template <typename T>
T &&ForwardTo(typename RemoveReference<T>::type &value) {
  return static_cast<T &&>(value);
}

template <typename T>
T &&ForwardTo(typename RemoveReference<T>::type &&value) {
  return static_cast<T &&>(value);
}

#define Forward(type, value) ForwardTo<type>(value)

template <typename T, typename... Args>
void Construct(T *target, Args &&...args) {
  new (target) T(Forward(Args, args)...);
}

struct Text {
  Text(int, const char *text) : value(text[0]) {}
  char value;
};

struct Bytes {
  explicit Bytes(const char (&bytes)[4]) : value(bytes[2]) {}
  char value;
};

int main() {
  alignas(Text) unsigned char textStorage[sizeof(Text)];
  Construct((Text *)textStorage, 0, "ok");
  if (((Text *)textStorage)->value != 'o')
    return 1;

  char bytes[4] = {'a', 'b', 'c', 0};
  alignas(Bytes) unsigned char bytesStorage[sizeof(Bytes)];
  Construct((Bytes *)bytesStorage, bytes);
  return ((Bytes *)bytesStorage)->value == 'c' ? 0 : 2;
}
