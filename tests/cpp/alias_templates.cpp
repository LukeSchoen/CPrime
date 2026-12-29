// Alias templates: `template <class T> using Ptr = T*;`.  A name that stands for
// a *type* with parameters, replayed at each use - the shape modern C++ writes
// its type functions in (`remove_const_t`, `enable_if_t`, `Ptr<T>`), and the
// largest in-scope gap the G8.2 census found in CPrime's conformance corpus.
extern "C" int printf(const char*, ...);

// The plain shapes: pointer, reference, array, and a dependent nested type.
template <class T> using Ptr = T*;
template <class T> using Ref = T&;
template <class T> using ConstRef = const T&;
template <class T, int N> using Arr = T[N];

template <class T> struct Box { T v; T get() const { return v; } };
template <class T> using BoxPtr = Box<T>*;

// An alias that names a *class-template* instantiation, and one whose body uses
// another alias: the replay is recursive, which is what makes `_t` traits work.
template <class T> using ConstBox = Box<const T>;
template <class T> using PtrBox = Ptr<Box<T>>;

// A qualified alias, the shape a header writes inside its own namespace.
namespace lib {
  template <class T> using Ptr = T*;
}

// An alias in a template's own parameter list and return type.
template <class T> Ptr<T> pick(Ptr<T> a, Ptr<T> b, int which) { return which ? b : a; }
template <class T> using Same = Ptr<T>;

Ptr<int> g_ptr;
Arr<int, 3> g_arr = {1, 2, 3};

int main() {
  int x = 7, y = 9;
  Ptr<int> p = &x;
  Ref<int> r = x;
  ConstRef<int> cr = y;
  Box<int> b;
  b.v = 5;
  BoxPtr<int> bp = &b;
  PtrBox<int> pb = &b;
  Same<int> s = &y;
  lib::Ptr<int> lp = &x;
  printf("%d %d %d %d\n", *p, r + cr + b.get(), bp->v, pb->v);
  printf("%d %d %d %d\n", *s, *lp, g_ptr == 0, g_arr[2]);
  printf("%d\n", *pick(&x, &y, 1));
  return 0;
}
