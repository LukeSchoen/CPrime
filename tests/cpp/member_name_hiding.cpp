// An unqualified member call hides a namespace-scope function of the same
// name.  A leading `::` still selects the global overload set from a member.
#include <cstdio>

int Select(int) {
  return 1;
}

struct Owner {
  static int Select(int) {
    return 2;
  }
  static int Run() {
    return Select(0) + ::Select(0);
  }
};

int main() {
  printf("%d\n", Owner::Run());
  return Owner::Run() == 3 ? 0 : 1;
}
