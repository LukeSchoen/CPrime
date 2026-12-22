template <typename T>
auto absolute(const T& value);

template <typename T>
auto absolute(const T& value) {
  return value < 0 ? -value : value;
}

double use(double value) {
  return absolute(value);
}
