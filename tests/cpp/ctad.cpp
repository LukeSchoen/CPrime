// Class template argument deduction from a braced initializer
// ([dcl.type.class.deduct]): a class-template name written with no argument
// list is a *deduced* placeholder that the initializer resolves.  `Box box{7}`
// is `Box<int>` through the aggregate, and `Bag bag{1, 2, 3, 4}` and the
// shipped `std::vector values{5, 6, 7}` through their `initializer_list<T>`
// constructor.  (The copy-list-initialization spelling `std::vector v = {8,
// 9}` deduces the same way in cprime and is deliberately not frozen here:
// `cpc.exe` rejects it as "requires an initializer", so the corpus cannot
// agree with the oracle on that spelling.
#include <initializer_list>
#include <vector>

extern "C" int printf(const char*, ...);

template <class T>
struct Box { T value; };

template <class T>
struct Bag {
  int count;
  Bag(std::initializer_list<T> values) : count(0) {
    for (const T* p = values.begin(); p != values.end(); ++p) ++count;
  }
};

int main() {
  Box box{7};
  Box letter{'x'};
  Bag bag{1, 2, 3, 4};
  std::vector values{5, 6, 7};
  std::vector<int>* typed = &values;      // the deduced type is vector<int>
  printf("%d %d %d %ld %d %d\n", box.value, (int)letter.value, bag.count,
         (long)values.size(), values[0], typed->back());
  return 0;
}
