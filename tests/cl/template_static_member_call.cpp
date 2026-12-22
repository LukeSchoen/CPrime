template <typename T>
struct Matrix {
  static Matrix Identity();

  T value;
};

template <typename T>
Matrix<T> Matrix<T>::Identity() {
  return Matrix{1};
}

int main() {
  Matrix<int> identity = Matrix<int>::Identity();
  return identity.value == 1 ? 0 : 1;
}
