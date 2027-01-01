struct Pair {
  int first;
  int second;
  int sum() const { return first + second; }
};

int main() {
  Pair value{2, 3};
  auto& [left, right] = value;
  return left != 2 || right != 3 || value.sum() != 5;
}
