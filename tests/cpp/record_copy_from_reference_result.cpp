#include <cstdio>

struct Value {
  int member;
};

const Value &selected(const Value &value, int &calls) {
  ++calls;
  return value;
}

int main() {
  Value source = {4};
  int calls = 0;
  Value copy = selected(source, calls);
  copy.member += 3;
  std::printf("%d %d %d\n", source.member, copy.member, calls);
  return source.member == 4 && copy.member == 7 && calls == 1 ? 0 : 1;
}
