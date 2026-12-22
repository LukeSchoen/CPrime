template <typename T>
int primitive(const T& value) {
  return value;
}

int use() {
  char value = 0;
  return primitive(value);
}
