// <variant> stage 2: visitation over a generic lambda, comparisons, and a
// variant with more than four alternatives.  The golden is CPrime's answer.
#include <variant>
#include <cstdio>

int main() {
  std::variant<int, double> number{21};
  int seen = std::visit([](auto item) {
    return static_cast<int>(item);
  }, number);
  std::variant<int, double> same{21};
  std::variant<int, double> later{22};
  printf("visit %d\n", seen);
  printf("compare %d %d %d %d\n", number == same, number != later,
         same < later, later > same);

  std::variant<int, char, long, short, unsigned> five;
  five = 3;
  printf("five %d %d\n", (int)five.index(), std::get<int>(five));
  return 0;
}
