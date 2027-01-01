#include <type_traits>

struct Record {
  int value;
  int &reference;
};

int main() {
  int referred = 3;
  const Record record = {2, referred};
  int local = 5;

  static_assert(std::is_same<decltype(local), int>::value);
  static_assert(std::is_same<decltype((local)), int &>::value);
  static_assert(std::is_same<decltype(record.value), int>::value);
  static_assert(std::is_same<decltype(record.reference), int &>::value);
  static_assert(std::is_same<decltype((record.value)), const int &>::value);

  auto capture = [local, &alias = referred] {
    static_assert(std::is_same<decltype(local), int>::value);
    static_assert(std::is_same<decltype((local)), const int &>::value);
    static_assert(std::is_same<decltype(alias), int &>::value);
    return local + alias;
  };

  return capture() == 8 ? 0 : 1;
}
