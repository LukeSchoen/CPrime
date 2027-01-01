#include <cstdio>

struct Value {
  int member;
  constexpr int get() const;
  constexpr int add(int amount);
};

constexpr int Value::get() const {
  return member;
}

constexpr int Value::add(int amount) {
  member += amount;
  return member;
}

constexpr int change(Value value) {
  value.member += 3;
  return value.member;
}

constexpr int run() {
  Value value{4};
  int result = value.add(3);
  int copied = change(value);
  return result + value.get() + copied + value.member;
}

static_assert(run() == 31);

int main() {
  std::printf("%d\n", run());
  return run() != 31;
}
