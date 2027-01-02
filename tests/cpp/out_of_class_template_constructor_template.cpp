template<class T>
struct Box {
  T value;
  Box() : value(0) {}
  template<int N>
  Box(const T (&array)[N]);
};

template<class T>
template<int N>
Box<T>::Box(const T (&array)[N]) : value(array[0]) {}

int main() {
  int values[1] = {7};
  Box<int> box(values);
  return box.value == 7 ? 0 : 1;
}
