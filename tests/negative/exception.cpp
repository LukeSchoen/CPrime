// RTTI is not built yet; `typeid` has to say so rather than compile to
// something else.  (Exceptions are in the set now and live in tests/cpp/.)
int main() {
  int x = 0;
  return typeid(x) == typeid(int) ? 0 : 1;
}
