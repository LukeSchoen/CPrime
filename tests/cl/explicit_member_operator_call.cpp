struct Numbers {
  Numbers() : first(20), second(22) {}

  int &operator[](int index) {
    return index ? second : first;
  }
  const int &operator[](int index) const {
    return index ? second : first;
  }

  int Sum() const {
    return operator[](0) + operator[](1);
  }

  int first;
  int second;
};

int main() {
  Numbers values;
  return values.Sum() == 42 ? 0 : 1;
}
