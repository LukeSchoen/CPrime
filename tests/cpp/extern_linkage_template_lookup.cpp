// Templates and namespaces inside a brace-form language-linkage block take the
// ordinary declaration path, and a leading `::` call stays in global scope even
// when an enclosing namespace declares the same name with a converting overload.
extern "C++" {
namespace linked {
template <class T> struct Box { T value; };
template <class T> T identity(T value) { return value; }
}

inline int global_overload(int value) { return value; }
inline int global_overload(long value) { return value + 100; }
}

extern "C" static int static_linkage = 11;
extern "C" static int static_linkage_value() { return 7; }
template <class T> struct extern_template_type { int value() { return 3; } };
extern template class extern_template_type<int>;

namespace shadow {
inline int global_overload(double) { return 99; }
inline int use_global() { return ::global_overload(7); }
}

int main() {
  linked::Box<int> box = { 4 };
  if (box.value != 4) return 1;
  if (linked::identity(box.value) != 4) return 2;
  if (shadow::use_global() != 7) return 3;
  if (static_linkage + static_linkage_value() != 18) return 4;
  extern_template_type<int> value;
  if (value.value() != 3) return 5;
  return 0;
}
