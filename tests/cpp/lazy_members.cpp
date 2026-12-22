// Three things a header-heavy program relies on:
//   - a class-template member is instantiated only when it is used, so one that
//     is invalid for an argument type is fine as long as it is never called for
//     that type;
//   - a prototype followed by the definition keeps the definition's parameter
//     names;
//   - a declaration nothing reaches is not a link error.
extern "C" int printf(const char*, ...);

int takeInt(int);
int takeInt(int x) { return x + 1; }

int neverDefinedAndNeverCalled(int);

template <class T>
struct Box {
  T v;
  Box(T x) { v = x; }
  T get() { return v; }
  // Only valid when T converts to int; never called for double.
  int onlyInt() { return takeInt(v); }
};

int main() {
  Box<double> d(1.5);
  Box<int> i(4);
  printf("%f %d %d\n", d.get(), i.get(), i.onlyInt());
  printf("%d\n", takeInt(41));
  return i.get();
}
