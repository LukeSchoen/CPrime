// A static member of a class-template instance is a value before the call that
// follows it, even when a class-template-id elsewhere in the same expression
// is a temporary rather than a qualified member.
#include <cstdio>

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
  Matrix<int> matrix = Matrix<int>::Identity();
  std::printf("%d\n", matrix.value);
  return matrix.value == 1 ? 0 : 1;
}
