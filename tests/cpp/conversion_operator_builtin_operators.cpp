int cell = 41;
int conversions;

struct IntRef {
  operator int&() { ++conversions; return cell; }
};

struct Ptr {
  int *pointer;
  operator int*() const { return pointer; }
};

int main() {
  IntRef ref;
  ref += 1;
  if (cell != 42 || conversions != 1) return 1;
  if (ref++ != 42 || cell != 43) return 2;
  Ptr p = {&cell};
  if (*p != 43) return 3;
  *p = 7;
  return cell != 7;
}
