// EXPECT_EXIT: 0
// A class with no operator[] but with a conversion to a pointer uses the
// built-in pointer-plus-index path for `rows[0][0]`.  Unrelated free operator+
// templates must not become candidates for the class and index, which would
// instantiate their bodies even though the built-in subscript wins.
struct String
{
  String(const char *text) {}
};

template<typename T> String operator +(const T &lhs, const String &rhs)
{
  String result = String(lhs);
  return result;
}

struct Vector
{
  double values[3];

  operator double*() { return values; }
  operator const double*() const { return values; }
};

struct Matrix
{
  Vector rows[3];

  double GetFirstPlusOne()
  {
    return rows[0][0] + 1;
  }
};

int main()
{
  Matrix matrix = {};
  matrix.rows[0].values[0] = 41;
  return matrix.GetFirstPlusOne() == 42 ? 0 : 1;
}
