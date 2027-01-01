#include <type_traits>

struct Record {
  int number;
  int &reference;
  unsigned bits : 3;
};

int main() {
  int referred = 5;
  Record record = {3, referred, 6};
  auto [number, reference, bits] = record;
  number = 9;
  reference = 7;
  bits = 2;

  static_assert(std::is_same<decltype(reference), int &>::value);
  static_assert(std::is_same<decltype(bits), unsigned>::value);
  if (record.number != 3 || referred != 7 || record.bits != 6) return 1;

  const auto &[constant_number, constant_reference, constant_bits] = record;
  static_assert(std::is_same<decltype(constant_number), const int>::value);
  static_assert(std::is_same<decltype(constant_reference), int &>::value);
  static_assert(std::is_same<decltype(constant_bits), const unsigned>::value);
  constant_reference = 8;
  if (&constant_number != &record.number || referred != 8 || constant_bits != 6)
    return 2;
  return 0;
}
