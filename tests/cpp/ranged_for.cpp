// Ranged `for` - `for (decl : range) body` - over an array, over a class with
// `begin()`/`end()`, over a string literal, over a returned object and over a
// temporary.  The range object's *address* is kept rather than a copy, so a
// reference loop variable writes through to the original; `break` and `continue`
// behave as in any other loop.
//
// A top-level `:` in the `for` header (not a `::`) is what marks the ranged form.
#include <cstdio>

struct Range {
  int a[4];
  Range() { a[0] = 1; a[1] = 2; a[2] = 3; a[3] = 4; }
  const int* begin() const { return a; }
  const int* end() const { return a + 4; }
};

struct Mutable {
  int v[3];
  Mutable() { v[0] = 2; v[1] = 4; v[2] = 6; }
  int* begin() { return v; }
  int* end() { return v + 3; }
};

Range make_range() {
  Range r;
  return r;
}

int main() {
  int arr[5] = {1, 2, 3, 4, 5};
  int t = 0;
  for (int x : arr) t += x;
  printf("%d\n", t);

  // `auto`, and a reference that writes through.
  int doubled = 0;
  for (auto x : arr) doubled += x;
  for (int& x : arr) x = x * 2;
  int u = 0;
  for (const int& x : arr) u += x;
  printf("%d %d %d\n", doubled, u, arr[4]);

  // A class with begin()/end(), and `break`/`continue` in the body.
  Range r;
  int s = 0;
  for (int x : r) {
    if (x == 2) continue;
    if (x == 4) break;
    s += x;
  }
  printf("%d\n", s);

  // A mutable range: the loop variable writes back.
  Mutable m;
  for (int& x : m) x = x + 1;
  printf("%d %d %d\n", m.v[0], m.v[1], m.v[2]);

  // A string literal, a returned object and a temporary all bind a range.
  int chars = 0;
  for (char c : "abc") chars += (int)c;
  int from_ret = 0;
  for (int x : make_range()) from_ret += x;
  int from_tmp = 0;
  for (int x : Range()) from_tmp += x;
  printf("%d %d %d\n", chars, from_ret, from_tmp);

  // A nested loop over two ranges.
  int pairs = 0;
  for (int x : arr) for (int y : r) pairs += (x > 0 && y > 0) ? 1 : 0;
  printf("%d\n", pairs);
  return 0;
}
