template<class T>
struct Base {
  T value;
};

template<class T>
struct Derived : Base<T> {
  int value;
  int set() {
    Base<T>::value = 3;
    value = 4;
    return Base<T>::value + value;
  }
};

template<class T>
struct SelfQualified {
  int value;
  int read() const { return SelfQualified<T>::value; }
};

int main() {
  Derived<int> d;
  if (d.set() != 7) return 1;
  SelfQualified<int> s;
  s.value = 9;
  return s.read() == 9 ? 0 : 2;
}
