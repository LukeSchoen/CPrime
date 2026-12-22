// C++17 builds a by-value `auto` local directly from a same-type class prvalue.
// The declared copy/move constructors are not called and need no definition.
extern "C" int printf(const char*, ...);

struct List {
  List() {}
  List(const List&);
  List(List&&);
  ~List() {}
};

List makeList() {
  return List();
}

int main() {
  auto value = makeList();
  (void)value;
  printf("ok\n");
  return 0;
}
