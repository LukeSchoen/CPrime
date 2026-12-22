// `std::initializer_list<T>`: the compiler's half of the contract.  A braced
// list written where one of these is expected becomes a hidden array of T plus
// the two-word view over it (`first`, `count`), which is the layout the shipped
// <initializer_list> declares.  It works for a local, for a function parameter
// written as `f({...})`, and for a constructor that takes one.
//
// The class below also pins down a real ordering bug: a data member declared
// *after* a member function used to disappear from a class template's member
// list, because the deferred-body drain truncated that list while emitting a
// body.  `total` is declared after `sum`, and the constructor after both.
#include <initializer_list>
#include <cstdio>

int sum(std::initializer_list<int> xs) {
  int t = 0;
  for (const int* p = xs.begin(); p != xs.end(); p++) t += *p;
  return t;
}

int count_of(std::initializer_list<int> xs) { return (int)xs.size(); }

struct Bag {
  int n;
  int items[8];
  Bag(std::initializer_list<int> xs) : n(0) {
    for (const int* p = xs.begin(); p != xs.end(); p++) {
      items[n] = *p;
      n++;
    }
  }
  int at(int i) const { return items[i]; }
  int total() const {
    int t = 0;
    for (int i = 0; i < n; i++) t += items[i];
    return t;
  }
};

int main() {
  std::initializer_list<int> l = {1, 2, 3};
  printf("%d %d %d\n", (int)l.size(), (int)*l.begin(), sum(l));

  printf("%d %d\n", sum({4, 5, 6}), count_of({7}));
  printf("%d\n", sum({}));

  Bag b{10, 20, 30};
  Bag c = {1, 2};
  printf("%d %d %d %d %d\n", b.n, b.at(0), b.total(), c.n, c.total());
  return 0;
}
