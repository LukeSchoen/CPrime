template <typename Compare>
int apply(Compare&& compare) {
  return compare(1, 2);
}

int use() {
  return apply([&](int left, int right) -> bool { return left < right; });
}
