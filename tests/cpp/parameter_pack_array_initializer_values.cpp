template <typename... Args>
int sum_values(Args&&... args) {
  int values[] = {args...};
  int total = 0;
  for (int value : values) total += value;
  return total;
}

int main() {
  int middle = 5;
  return sum_values(1, middle, 3) != 9;
}
