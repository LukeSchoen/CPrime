struct Widget {
  int value;
};

int sample() { return 11; }
int values[2][3];

int main() {
  auto value(1);
  auto scaled{2.5};
  auto widget{Widget{3}};
  auto row = values[0];
  auto whole = values;
  auto function = sample;
  auto lambda = [](int n) { return n + 1; };
  int (*pointer)(int) = lambda;
  int (*rows)[3] = whole;
  return value == 1 && scaled == 2.5 && widget.value == 3 && row[1] == 0
         && rows[1][2] == 0 && function == sample && pointer(4) == 5 ? 0 : 1;
}
