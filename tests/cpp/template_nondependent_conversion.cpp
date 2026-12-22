// Only parameter types that mention a template parameter participate in
// deduction.  A concrete `long` parameter still accepts an int through the
// ordinary conversion rank, including when the call is replayed from a class
// template's constructor body.
extern "C" int printf(const char*, ...);

template <class T>
long copy_values(T* target, const T* source, long count) {
  for (long i = 0; i < count; ++i) target[i] = source[i];
  return count;
}

template <class T>
struct Matrix {
  T values[16];
  Matrix(const T* source) { copy_values(values, source, 16); }
};

int main() {
  int source[16] = {7};
  Matrix<int> matrix(source);
  printf("%d\n", matrix.values[0]);
  return 0;
}
