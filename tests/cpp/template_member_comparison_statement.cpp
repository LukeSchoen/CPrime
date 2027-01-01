template<class T>
struct Box {
  static int value;
};

template<class T>
int Box<T>::value = 3;

int main() {
  Box<int>::value == 3;
  return Box<int>::value == 3 ? 0 : 1;
}
