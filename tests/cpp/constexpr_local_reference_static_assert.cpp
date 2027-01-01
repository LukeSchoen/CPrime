struct Value { int number; };
struct Outer { int prefix; Value member; };

constexpr Value value{9};
constexpr Outer outer{3, {7}};

int main() {
  const Value& direct = value;
  const Value& nested = outer.member;
  const Value& alias = direct;
  static_assert(direct.number == 9);
  static_assert(nested.number == 7);
  static_assert(alias.number == 9);
  return direct.number != 9 || nested.number != 7 || alias.number != 9;
}
