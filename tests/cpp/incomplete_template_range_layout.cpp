// A class template may be named in a signature before one of its arguments is
// complete.  Its layout must be laid out only after that argument is defined;
// otherwise a range value is copied as an empty object and its iterators read
// outside the caller's storage.
#include <cstdio>

class Iterator;

template <typename It>
struct Range {
  It first;
  It last;

  Range(It a, It b) : first(a), last(b) {}
  It begin() const { return first; }
  It end() const { return last; }
};

struct Node {
  int *values;

  explicit Node(int *data) : values(data) {}
  Iterator begin() const;
  Iterator end() const;
  Range<Iterator> children() const;
};

class Iterator {
  int *value;

public:
  explicit Iterator(int *at) : value(at) {}

  bool operator!=(const Iterator &other) const { return value != other.value; }
  int &operator*() const { return *value; }
  Iterator &operator++() { ++value; return *this; }
};

Iterator Node::begin() const { return Iterator(values); }
Iterator Node::end() const { return Iterator(values + 3); }

Range<Iterator> Node::children() const {
  return Range<Iterator>(begin(), end());
}

static int sum_children(const Node &node) {
  const auto &range = node.children();
  int sum = 0;
  for (int &value : range) sum += value;
  return sum;
}

int main() {
  int values[3] = {11, 29, 73};
  Node node(values);
  int sum = sum_children(node);
  printf("%d\n", sum);
  return sum == 113 ? 0 : 1;
}
