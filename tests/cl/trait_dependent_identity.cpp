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
struct AdditiveIdentity;

template <typename T>
constexpr auto Zero() {
  return AdditiveIdentity<typename RemoveReference<T>::type>::Value();
}

template <typename T>
struct Vector {
  T value;
};

template <>
struct AdditiveIdentity<int> {
  static int Value() { return 0; }
};

template <typename T>
struct AdditiveIdentity<Vector<T>> {
  static Vector<T> Value() { return Vector<T>{0}; }
};

template <typename T>
int Take(typename RemoveReference<T>::type value) {
  return value;
}

int main() {
  int value = 7;
  int &reference = value;
  Vector<int> vector{9};

  int zero = Zero<int &>();
  Vector<int> vectorZero = Zero<decltype(vector) &>();
  return zero == 0 && vectorZero.value == 0 && Take<int &>(4) == 4 ? 0 : 1;
}
