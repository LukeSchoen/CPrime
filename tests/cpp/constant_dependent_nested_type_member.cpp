struct FalseValue {
  typedef FalseValue type;
  static constexpr bool value = false;
};

template <class T>
struct Reader {
  static constexpr bool result = T::type::value;
};

static_assert(!Reader<FalseValue>::result);

int main() { return Reader<FalseValue>::result; }
