struct Value { int numbers[3]; };

inline int checked() {
  constexpr int values[] = {4, 9};
  static_assert(values[0] == 4 && values[1] == 9);
  static_assert(sizeof(values[100]) == sizeof(int));
  return values[1];
}

int main() {
  constexpr Value value{{4, 9}};
  constexpr int matrix[2][2] = {{1, 2}, {3}};
  static_assert(value.numbers[2] == 0);
  static_assert(matrix[1][1] == 0);
  return checked() != 9 || matrix[0][1] != 2;
}
