template <typename T>
struct Base {
  int value;
  Base& operator=(const Base& rhs) {
    value = rhs.value;
    return *this;
  }
};

template <typename T>
struct Derived : Base<T> {
  Derived& operator=(const Derived& rhs) {
    Base<T>::operator=(rhs);
    return *this;
  }
};

int main() {
  Derived<int> a, b;
  a.value = 7;
  b = a;
  return b.value == 7 ? 0 : 1;
}
