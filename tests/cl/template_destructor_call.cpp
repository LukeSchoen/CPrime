template <typename Key, typename Value>
struct Pair {
  Key key;
  Value value;

  Pair &operator=(const Pair &rhs) {
    this->~Pair<Key, Value>();
    new (this) Pair(rhs);
    return *this;
  }
};

int main() {
  Pair<int, int> left = {1, 2};
  Pair<int, int> right = {3, 4};
  left = right;
  return left.key == 3 && left.value == 4 ? 0 : 1;
}
