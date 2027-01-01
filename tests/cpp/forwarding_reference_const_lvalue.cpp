struct Dispatch {
  int direct() { return 0; }

  template <class Arg>
  int direct(Arg&&) { return 1; }
};

int through_const_reference(const int& value) {
  Dispatch dispatch;
  return dispatch.direct(value);
}

int main() {
  int value = 4;
  return through_const_reference(value) != 1;
}
