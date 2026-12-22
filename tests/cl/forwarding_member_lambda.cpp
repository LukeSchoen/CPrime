template <typename Compare>
int apply(int first, int second, Compare&& compare) {
  return compare(first, second);
}

struct Owner {
  bool less(int left, int right) const { return left < right; }
  int run() {
    return apply(1, 2, [&](int left, int right) -> bool {
      return this->less(left, right);
    });
  }
};
