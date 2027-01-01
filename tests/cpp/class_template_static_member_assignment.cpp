template<class T>
struct Storage {
  static int value;
};

template<class T>
int Storage<T>::value = 5;

int main() {
  Storage<int>::value = 9;
  return Storage<int>::value != 9;
}
