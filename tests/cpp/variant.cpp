// The shipped <variant> fence.  This first section is stage 1: construction,
// assignment, indexed/type access, emplace, get_if, monostate and the traits.
#include <variant>
#include <type_traits>
#include <cstdio>

int main() {
  std::variant<int, double, char> value;
  printf("default %d %d\n", (int)value.index(), std::get<int>(value));

  value = 7;
  printf("int %d %d\n", (int)value.index(), std::get<0>(value));

  value = 2.5;
  printf("double %d %d\n", (int)value.index(),
         (int)(std::get<double>(value) == 2.5));

  int* integer = std::get_if<int>(&value);
  char* character = std::get_if<char>(&value);
  printf("get_if %d %d\n", integer == 0, character == 0);

  value.emplace<char>('z');
  printf("emplace %d %d\n", (int)value.index(),
         std::get<char>(value) == 'z');

  std::variant<std::monostate, int> empty;
  printf("monostate %d %d\n", (int)empty.index(),
         std::holds_alternative<std::monostate>(empty));

  std::variant<int, double, char> converted{2.5};
  printf("converted %d %d\n", (int)converted.index(),
         (int)(std::get<1>(converted) == 2.5));

  printf("traits %d %d %d\n",
         (int)std::variant_size<std::variant<int, double> >::value,
         std::is_same<std::variant_alternative<0,
             std::variant<int, double> >::type, int>::value,
         std::is_same<std::variant_alternative<1,
             std::variant<int, double> >::type, double>::value);
  return 0;
}
