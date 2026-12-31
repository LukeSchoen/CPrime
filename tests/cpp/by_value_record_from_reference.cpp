// Passing an lvalue through a reference to a by-value record parameter still
// constructs a new parameter object.  The copy constructor must run there;
// treating the argument as non-record because its expression type is T& makes
// the callee shallow-copy and destroy the caller's resource.
#include <cstdio>

struct Value {
  int *data;

  explicit Value(int initial) : data(new int(initial)) {}

  Value(Value &&other) noexcept : data(other.data) {
    other.data = nullptr;
  }

  Value(const Value &other) : data(new int(*other.data)) {}

  ~Value() {
    delete data;
    data = nullptr;
  }

  int get() const { return *data; }
};

static int consume(Value copy) {
  return copy.get();
}

int main() {
  Value source(42);
  Value &reference = source;
  int first = consume(reference);
  int second = consume(reference);
  printf("%d %d\n", first, second);
  return first == 42 && second == 42 ? 0 : 1;
}
