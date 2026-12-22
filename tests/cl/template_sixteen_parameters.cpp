// Function-template deduction covers all sixty-four function parameter slots,
// not just the eight slots used by the template's own parameter list.
struct Matrix {
  int sum;
};

template <typename T>
struct MatrixMaker {
  template <typename U>
  static Matrix Create(U a0, U a1, U a2, U a3, U a4, U a5, U a6, U a7,
                       U a8, U a9, U a10, U a11, U a12, U a13, U a14, U a15)
  {
    Matrix result;
    result.sum = (int)(a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7
                       + a8 + a9 + a10 + a11 + a12 + a13 + a14 + a15);
    return result;
  }
};

int main()
{
  Matrix matrix = MatrixMaker<int>::Create(
      1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16);
  return matrix.sum == 136 ? 0 : 1;
}
