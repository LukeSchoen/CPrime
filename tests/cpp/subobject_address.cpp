// A namespace-scope pointer initialized from the *address of a sub-object*:
// `&a[1]` and `&s.m` are constant initializers whose address is the relocation
// of the whole object plus the offset the suffix names ([expr.unary.op]/3 makes
// both `&a[1]` and `&s.m` a `+` on the address, so the suffix walks by the
// element's size and the member's own offset).  The bytes are checked by
// *reading the pointer*, and an index that is not a constant stays a dynamic
// initializer rather than being folded to zero.
extern "C" int printf(const char*, ...);
struct Pair { int first; int second; };
struct Grid { int cells[2][2]; };
int numbers[3] = {10, 20, 30};
Pair pair_value = {5, 6};
Grid grid_value = {{{1, 2}, {3, 4}}};
int* at_one = &numbers[1];
int* at_member = &pair_value.second;
int* at_nested = &grid_value.cells[1][0];
int* decayed = numbers;
const int* at_two = &numbers[2];
int runtime_index = 1;
int* dynamic_at = &numbers[runtime_index];
int main() {
  printf("%d %d %d %d %d %d\n", *at_one, *at_member, *at_nested, *decayed,
         *at_two, *dynamic_at);
  return (*at_one == 20 && *at_member == 6 && *at_nested == 3 && *decayed == 10
          && *at_two == 30 && *dynamic_at == 20) ? 0 : 1;
}
