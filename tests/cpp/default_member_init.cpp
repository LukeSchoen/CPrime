// Default member initializers ([class.base.init]/9): the initializer a data
// member's declaration carries runs wherever the member is not named by a
// member initializer list or a brace list - for a local, a temporary, a
// namespace-scope object, and a `constexpr` object alike.  A sibling member may
// be named from inside one; it is read through `this`, so declaration order is
// the order the values are visible in.
#include <cstdio>

int calls = 0;
int next_value() { ++calls; return 4; }

int shared = 5;

// A scalar, a braced scalar, an empty braced scalar, a partially braced array, a
// nested array, a string, a reference, a const reference, a pointer, and one
// member that names another.
struct Value {
  int first = next_value();
  int second = first + 3;
  const long long invalid = -1;
  const int braced = {7};
  const int zero = {};
  const int values[3] = {2, 4};
  const int grid[2][2] = {{1}, {3, 4}};
  const char label[4] = "abc";
  int& reference = shared;
  const int& constant_reference = shared;
  const int* const pointer = &shared;
};

struct Pair {
  int first;
  int second;
};

// A class member with its own default member initializer, and a data member
// whose initializer calls a constructor.
struct Box {
  int value;
  explicit Box(int input) : value(input) {}
};

struct Widget {
  int scalar = {7};
  Pair pair = {1, 2};
  Box box = {9};
  Value member;
};

// A user-declared constructor that names one member: the others keep their
// default member initializers.
struct Mixed {
  int kept = 21;
  int given;
  Mixed() : given(2) {}
};

// The same shape at namespace scope, built before `main`.
Value global_value;
Widget global_widget;

// A `constexpr` object: the evaluator must build the member values, not read
// the image's zeroes.  Its initializers are constants (a `constexpr` object
// cannot have a member whose initializer is not one).
struct Constant {
  int first = 4;
  int second = 7;
  const int values[3] = {2, 4};
};
constexpr Constant constant{};
static_assert(constant.first == 4 && constant.second == 7, "a constexpr object");
static_assert(constant.values[1] == 4 && constant.values[2] == 0, "braced members");

Value make() { return Value{}; }

int main() {
  Value value;
  printf("value %d %d %lld %d %d %d %d %d %d %d %d %d %d %d\n",
         value.first, value.second, value.invalid, value.braced, value.zero,
         value.values[0], value.values[1], value.values[2],
         value.grid[0][0], value.grid[0][1], value.grid[1][0], value.grid[1][1],
         (int)value.label[2], (int)value.label[3]);
  printf("refs %d %d %d\n", value.reference, value.constant_reference, *value.pointer);

  Widget widget;
  printf("widget %d %d %d %d %d\n", widget.scalar, widget.pair.first,
         widget.pair.second, widget.box.value, widget.member.second);

  Mixed mixed;
  printf("mixed %d %d\n", mixed.kept, mixed.given);

  printf("global %d %d %d %d\n", global_value.first, global_value.second,
         global_widget.member.second, global_widget.box.value);

  Value temporary = make();
  printf("temporary %d %d %d\n", temporary.first, temporary.second,
         Value{}.second);
  printf("calls %d\n", calls);
  return 0;
}
