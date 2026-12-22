template <typename T>
int Measure(T *value) {
  return 1;
}

template <typename T>
int Measure(const T &value) {
  return 2;
}

int main() {
  const int *pointer = 0;
  return Measure(pointer) == 1 ? 0 : 1;
}
