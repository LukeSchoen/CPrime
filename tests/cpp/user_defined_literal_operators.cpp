constexpr unsigned long long operator "" _identity(unsigned long long value) {
  return value;
}

constexpr int operator "" _kind(unsigned long long) {
  return 1;
}

constexpr int operator "" _kind(long double) {
  return 2;
}

constexpr int operator "" _spelling(const char *text) {
  return text[0] == '0' && text[1] == 'x' && text[2] == 'A' && text[3] == 0;
}

constexpr int operator "" _raw(unsigned long long) {
  return 7;
}

template <char... Digits>
constexpr unsigned operator "" _pack() {
  return sizeof...(Digits);
}

static_assert(21_identity == 21);
static_assert(0xAB_kind == 1);
static_assert(1.25_kind == 2);
static_assert(0xA_spelling == 1);
static_assert(0xA_raw == 7);
static_assert(0xAB_pack == 4);

int main() {
  return 21_identity != 21 || 0xAB_kind != 1 || 1.25_kind != 2
      || 0xA_spelling != 1 || 0xA_raw != 7 || 0xAB_pack != 4;
}
