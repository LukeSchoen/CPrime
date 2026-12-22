// A member body reads its own class's members: an unqualified name in a member
// function resolves at the *class* scope, which sits between the innermost
// block and the enclosing namespace ([basic.lookup.unqual]/7).  A
// namespace-scope name of the same spelling must not win - the shape below is
// `initializer_list::count` against `std::count`, which is how it was found.
extern "C" int printf(const char*, ...);
#include <cstddef>

namespace lib {

// A decoy of the same spelling as the data member below, declared where the
// class's own namespace lookup would reach it.
template <class It, class T>
long count(It first, It last, const T& value);

template <class T>
struct Span {
  const T* first_;
  size_t   count;
  size_t size() const { return count; }
  const T* end() const { return first_ + count; }
};

}  // namespace lib

// The same shape in a class that is not a template.
long tally(long, long);

struct Plain {
  long first_;
  long tally;
  long size() const { return tally; }
};

int main() {
  int values[3] = {4, 5, 6};
  lib::Span<int> s;
  s.first_ = values;
  s.count = 3;
  int total = 0;
  for (const int* p = s.first_; p != s.end(); ++p) total += *p;
  printf("%d %d %d\n", (int)s.size(), total, (int)(s.end() - s.first_));

  Plain p;
  p.first_ = 10;
  p.tally = 4;
  printf("%d %d\n", (int)p.size(), (int)p.first_);
  return 0;
}
