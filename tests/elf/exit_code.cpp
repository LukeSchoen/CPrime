constexpr int expected = 37;

int* make_value(int value);

int main(int argc, char**) {
  int* value = make_value(expected);
  int result = *value;
  delete value;
  return argc == 1 ? result : 1;
}
