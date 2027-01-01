#include <cstdio>

constexpr int global_value = 9;

constexpr int direct_reference() {
  const int &alias(global_value);
  return alias;
}

constexpr int list_reference() {
  const int &alias{global_value};
  return alias;
}

constexpr int copy_list_reference() {
  const int &alias = {global_value,};
  return alias;
}

constexpr int comma_reference() {
  const int &alias = (0, global_value);
  return alias;
}

constexpr int mutate() {
  int value = 3;
  int &alias = value;
  int *pointer = &value;
  int old = alias++;
  int current = ++*pointer;
  int before = (*pointer)--;
  int after = --alias;
  int chain = 0;
  chain = value = 7;
  value += 2;
  value *= 3;
  return old * 100000 + current * 10000 + before * 1000
      + after * 100 + value + chain;
}

constexpr int clauses() {
  int i = 0;
  int checks = 0;
  int total = 0;
  int first = 3, *pointer = &first, second = first + 1;
  int &alias = first, third = second + 1;
  for (i = 1, total = 2; ++checks, i < 4; ++i, ++total) {}
  *pointer += 1;
  return checks * 1000 + total * 100 + first + alias + second + third;
}

static_assert(direct_reference() == 9);
static_assert(list_reference() == 9);
static_assert(copy_list_reference() == 9);
static_assert(comma_reference() == 9);
static_assert(mutate() == 355334);
static_assert(clauses() == 4517);

int main() {
  int total = direct_reference() + list_reference() + copy_list_reference()
      + comma_reference() + mutate() + clauses();
  std::printf("%d\n", total);
  return total != 359887;
}
