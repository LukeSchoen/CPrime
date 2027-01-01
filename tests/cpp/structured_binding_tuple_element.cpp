#include <tuple>

struct Record {
  short value;
  template<unsigned I> short get() const { static_assert(I == 0); return value; }
};

namespace std {
  template<> struct tuple_element<0, Record> { using type = int; };
}

int main() {
  Record record = {17};
  auto& [value] = record;
  static_assert(__is_same(decltype(value), int));
  value = 257;
  return value == 257 && record.value == 17 ? 0 : 1;
}
