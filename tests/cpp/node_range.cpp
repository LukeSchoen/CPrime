// The class-iterator range-`for`: a range whose `begin()`/`end()` return an
// *iterator object* rather than a pointer is walked with the iterator's own
// `operator!=`, `operator++` and `operator*` - the shape `<list>`, `<map>` and
// every node container uses.  Covers the value and reference loop variables, a
// class element type and a container nested inside another.
#include <list>
#include <cstdio>

int main() {
  std::list<int> xs;
  xs.push_back(1);
  xs.push_back(2);
  xs.push_back(3);

  int sum = 0;
  for (int x : xs) sum += x;
  std::printf("%d\n", sum);

  // A reference loop variable writes through to the container.
  for (int& x : xs) x *= 100;
  int total = 0;
  for (int x : xs) total += x;
  std::printf("%d\n", total);

  // An explicit iterator walk agrees with the range form.
  int n = 0;
  std::list<int>::iterator it = xs.begin();
  while (it != xs.end()) { n += *it; ++it; }
  std::printf("%d %d\n", n, (int)xs.size());

  // A class element type, copied out of the list.
  std::list<std::list<int> > nested;
  nested.push_back(xs);
  nested.push_back(xs);
  int deep = 0;
  for (std::list<int> inner : nested) {
    for (int v : inner) deep += v;
  }
  std::printf("%d\n", deep);
  return 0;
}
