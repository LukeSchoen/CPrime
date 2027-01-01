struct Value {
  int member;
};

constexpr int mutate_value(int value) {
  value += 3;
  return value;
}

constexpr int mutate_reference(int &value) {
  value += 3;
  return value;
}

constexpr bool same_object(const Value *left, const Value *right) {
  return left == right;
}

constexpr int mutated_value_check(int changed, int aliased) {
  return changed == 7 && aliased == 7 ? 11 : 0;
}

constexpr int run() {
  int local = 4;
  int changed = mutate_value(local);
  int aliased = mutate_reference(local);
  Value value = {local};
  Value *pointer = &value;
  return mutated_value_check(changed, aliased) + same_object(pointer, &value);
}

static_assert(run() == 12);

int main() {
  return run() != 12;
}
