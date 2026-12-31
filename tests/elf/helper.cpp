struct Box {
  int value;
  Box() : value(37) {}
};

Box box;

int* make_value(int value) {
  return new int(value == 37 ? box.value : 1);
}
