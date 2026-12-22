// Catching a *base* class: a thrown object carries the list of its class and its
// bases, and a clause matches when its own type is in that list.  Before this,
// `catch (const Error&)` missed a `Range` object and the throw ended the process,
// which is what made `catch (std::exception&)` - the most common catch in real
// C++ - unusable.
//
// The negative half matters as much as the positive: a *sibling* class must not
// match, so the ordering of the clauses is observable.
#include <cstdio>
#include <exception>

int live = 0;

struct Error {
  virtual const char* what() const { return "Error"; }
  virtual ~Error() { live--; }
  Error() { live++; }
};

struct Range : Error {
  int lo, hi;
  Range(int l, int h) : lo(l), hi(h) {}
  virtual const char* what() const { return "Range"; }
};

struct Parse : Error {
  int at;
  Parse(int a) : at(a) {}
  virtual const char* what() const { return "Parse"; }
};

int classify(int k) {
  if (k == 0) throw Range(1, 9);
  if (k == 1) throw Parse(3);
  if (k == 2) throw std::exception();
  return 0;
}

int main() {
  // The base clause catches a derived object, and `what()` is the derived one.
  try {
    classify(0);
  } catch (const Error& e) {
    printf("0: %s\n", e.what());
  } catch (...) {
    printf("0: other\n");
  }

  // A sibling clause must not match, so control reaches the base clause.
  try {
    classify(1);
  } catch (const Range& r) {
    printf("1: range %d\n", r.hi);
  } catch (const Error& e) {
    printf("1: %s\n", e.what());
  }

  // The shipped <exception> hierarchy, caught as its base.
  try {
    classify(2);
  } catch (const std::exception& e) {
    printf("2: %s\n", e.what());
  }

  // A scalar still matches exactly, and nothing is caught for a value that is
  // not in the set.
  try {
    throw 12;
  } catch (const Error&) {
    printf("3: wrong\n");
  } catch (int v) {
    printf("3: int %d\n", v);
  }

  try {
    classify(3);
  } catch (...) {
    printf("4: no throw\n");
  }
  printf("live=%d\n", live);
  return 0;
}
