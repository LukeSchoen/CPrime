int never_defined();

int early(int value) {
  if (false) never_defined();
  do {
    return value;
  } while (never_defined());
}

int choose(int value) {
  if (value) return 1;
  return 0;
}

int main() {
  if (early(3) != 3) return 1;
  if (choose(0) != 0) return 2;
  return choose(1) == 1 ? 0 : 3;
}
