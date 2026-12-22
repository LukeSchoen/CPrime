struct Range {
  int values[2];

  struct Iterator {
    int *value;

    int &operator*() const { return *value; }
    Iterator &operator++() {
      ++value;
      return *this;
    }
    bool operator!=(const Iterator &other) const {
      return value != other.value;
    }
  };

  Iterator begin() { return Iterator{values}; }
  Iterator end() { return Iterator{values + 2}; }
  Iterator begin() const { return Iterator{const_cast<int *>(values)}; }
  Iterator end() const { return Iterator{const_cast<int *>(values) + 2}; }
};

int Sum(const Range &range) {
  int total = 0;
  for (const auto &value : range)
    total += value;
  return total;
}

int main() {
  Range range = {{2, 3}};
  return Sum(range) == 5 ? 0 : 1;
}
