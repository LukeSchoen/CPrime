// A dependent remove_reference<T>::type remains the identity trait's direct
// operand through a later partial specialization and through a non-deduced
// function parameter.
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
  int value = 3;
  Vector<int> vector{9};
  int zero = Zero<int&>();
  Vector<int> vectorZero = Zero<decltype(vector)&>();
  std::printf("%d %d %d\n", zero, vectorZero.value, Take<int&>(4));
  return zero == 0 && vectorZero.value == 0 && Take<int&>(4) == 4 ? 0 : 1;
}
