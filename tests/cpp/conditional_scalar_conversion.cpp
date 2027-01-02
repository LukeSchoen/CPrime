int conversions;

struct Value {
  operator int() {
    ++conversions;
    return 42;
  }
};

int choose(bool flag, Value& value, const int& number) {
  return flag ? value : number;
}

int reverse(bool flag, Value& value, const int& number) {
  return flag ? number : value;
}

int main() {
  Value value;
  const int number = 7;
  if (choose(true, value, number) != 42 || conversions != 1) return 1;
  if (choose(false, value, number) != 7 || conversions != 1) return 2;
  if (reverse(false, value, number) != 42 || conversions != 2) return 3;
  if (reverse(true, value, number) != 7 || conversions != 2) return 4;
  return 0;
}
