// Member and non-member operators participate in one overload set.  When their
// conversion rows tie, member function templates are ordered by their written
// parameter shapes, so the matrix overload wins over the generic U overload.
extern "C" int printf(const char*, ...);

template <class T>
struct Matrix {
  T value;

  template <class U>
  int operator*(const Matrix<U>&) const { return 7; }

  template <class U>
  int operator*(const U&) const { return 3; }
};

template <class T, class U>
Matrix<T> operator*(U, const Matrix<T>& right) {
  return Matrix<T>{ right.value + 100 };
}

struct Values {
  int operator[](int) { return 11; }
  int operator[](int) const { return 22; }
};

int main() {
  Matrix<double> left{ 1.0 };
  Matrix<double> right{ 2.0 };
  int product = left * right;
  Values values;
  const Values &readonly = values;
  printf("%d %d %d\n", product, values[0], readonly[0]);
  return 0;
}
