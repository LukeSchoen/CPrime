// Qualified lookup through a named namespace also sees the members injected by
// an unnamed namespace inside it.
namespace outer {
namespace inner {
namespace {
struct Item {
  int value;
};
int answer = 7;
int read_answer() { return answer; }
}
}
}

int main() {
  outer::inner::Item item = {outer::inner::read_answer()};
  return item.value == 7 ? 0 : 1;
}
