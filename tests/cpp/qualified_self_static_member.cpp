namespace test_ns {
template <typename T>
struct self {
  static ::test_ns::self<T> const value;
};
}

test_ns::self<int> object;

int main() { return 0; }
