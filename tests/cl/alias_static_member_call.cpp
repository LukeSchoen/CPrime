// A typedef made while the primary template is incomplete must see the members
// added when the primary template's definition arrives later.

template <class T>
struct Matrix;

using Mat = Matrix<double>;

template <class T>
struct Matrix {
  static Matrix Identity();

  T value;
};

template <class T>
Matrix<T> Matrix<T>::Identity()
{
  return Matrix{1};
}

int main()
{
  Mat matrix = Mat::Identity();
  return matrix.value == 1 ? 0 : 1;
}
