template<class T> struct Box {
  T value;
  Box(T v) : value(v) {}
};

int main() {
  Box box(3);
  Box other(2.5);
  return box.value == 3 && other.value == 2.5 ? 0 : 1;
}
