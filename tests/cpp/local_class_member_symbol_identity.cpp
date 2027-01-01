template<int N>
int from_template() {
  struct Local {
    int value() { return N; }
  };
  Local local;
  return local.value();
}

int from_function_one() {
  struct Local {
    int value() { return 3; }
  };
  Local local;
  return local.value();
}

int from_function_two() {
  struct Local {
    int value() { return 4; }
  };
  Local local;
  return local.value();
}

int main() {
  return from_template<7>() != 7 || from_template<8>() != 8
      || from_function_one() != 3 || from_function_two() != 4;
}
