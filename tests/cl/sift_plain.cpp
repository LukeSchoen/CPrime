template <typename Compare>
void Sift(int& values, int index, int count, Compare&& compare) {
  if (index < count) compare(values, 0);
}

bool less(int left, int right) { return left < right; }

void run(int& queue) {
  Sift(queue, 0, 1, [&](int const& left, int const& right) -> bool {
    return less(left, right);
  });
}
