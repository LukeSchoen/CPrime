template <typename T>
int primitive(const T& value);

template <typename T>
int primitive(const T& value) {
  return value;
}

inline int hash(const char& value) {
  return primitive(value);
}

int use() {
  char value = 0;
  return hash(value);
}
