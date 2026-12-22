// A braced call argument is initialized for each candidate parameter type
// during overload resolution.  A class with a synthesized implicit constructor
// remains aggregate-initializable, so {name, description} builds Report rather
// than treating the list as another list container.
extern "C" int printf(const char*, ...);

#include <initializer_list>

struct Label {
  int value;
  Label(int v = 0) : value(v) {}
  Label(const Label &other) : value(other.value) {}
  ~Label() {}
};

struct Report {
  Label name;
  Label description;
};

template <class T>
struct List {
  int PushBack(T&&) { return 1; }
  int PushBack(const T&) { return 2; }
  int PushBack(const List<T>&) { return 3; }
  int PushBack(std::initializer_list<T>) { return 4; }
};

int main() {
  Label name(4);
  Label description(5);
  List<Report> list;
  printf("%d\n", list.PushBack({ name, description }));
  return 0;
}
