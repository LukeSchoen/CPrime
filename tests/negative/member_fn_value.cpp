// A non-static member function named as a *value* - a bound member function
// pointer - is out of the accepted set: it has to be a located diagnostic, never
// a crash (G3.3, G6.1).  The path that emits a *called* member function used to
// read an argument list that was not there, and faulted.
struct S {
  int f() { return 1; }
};

int main() {
  S s;
  int x = s.f;
  return x;
}
