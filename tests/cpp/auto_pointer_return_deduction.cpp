double value;

auto* plain() { return &value; }
template<class T> auto* templated(T* input) { return input; }
template<class T> const auto* const_templated(T* input) { return input; }

int main() {
  static_assert(__is_same(decltype(plain()), double*));
  static_assert(__is_same(decltype(templated(&value)), double*));
  static_assert(__is_same(decltype(const_templated(&value)), const double*));
  return templated(&value) == &value
      && const_templated(&value) == &value ? 0 : 1;
}
