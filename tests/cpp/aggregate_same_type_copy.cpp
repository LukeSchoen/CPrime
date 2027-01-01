struct Inner {
  int number;
};

struct Value {
  int prefix;
  Inner member;
};

constexpr Value source{3, {9}};
constexpr Value copied = source;
static_assert(copied.prefix == 3);
static_assert(copied.member.number == 9);

int main() {
  Value first{5, {7}};
  Value second{first};
  constexpr Value nested{7, source.member};
  static_assert(nested.member.number == 9);
  return second.member.number == 7 && nested.prefix == 7 ? 0 : 1;
}
