struct Target {
  int value;
  explicit Target(int number) : value(number) {}
};

int use_default(Target target = 0) {
  return target.value;
}

int main() {
  return use_default() == 0 && use_default(Target(7)) == 7 ? 0 : 1;
}
