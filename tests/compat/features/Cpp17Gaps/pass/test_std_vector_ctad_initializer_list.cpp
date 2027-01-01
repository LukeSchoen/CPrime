// EXPECT_COMPILE_ARGS: -std=c++17
// C++17 gap probe: std_ctad_vector. A braced initializer list of any length
// deduces the class template's arguments through an `initializer_list<X>`
// constructor: `std::vector v{1, 2, 3}` is `std::vector<int>`, and a user
// class template deduces X from the list the same way.

#include <initializer_list>
#include <vector>

template<class T> struct Bag {
  int count;
  Bag(std::initializer_list<T> values) : count(0)
  {
    for (const T *value = values.begin(); value != values.end(); ++value)
      ++count;
  }
};

int main()
{
  std::vector values{1, 2, 3};
  std::vector<int> *typed = &values;
  if (typed->size() != 3) return 1;
  if (values[0] != 1 || values[2] != 3) return 2;
  Bag letters{'a', 'b'};
  return letters.count == 2 ? 0 : 3;
}
