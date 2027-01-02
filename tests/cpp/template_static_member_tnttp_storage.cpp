template<const char* N>
struct Ref {
  static const char* value;
};

template<const char* N>
const char* Ref<N>::value = N;

template<class T>
struct Table {
  static const char data[2];
  typedef Ref<data> Link;
};

template<class T>
const char Table<T>::data[2] = "t";

int main() {
  if (Table<int>::Link::value[0] != 't') return 1;
  if (Table<float>::Link::value[0] != 't') return 2;
  return 0;
}
