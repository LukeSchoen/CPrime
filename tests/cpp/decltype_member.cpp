// `decltype(member)::type`: a nested type named through the *declared* type of
// the class's own data member.  The member is written before the alias that
// names it, and the class template is instantiated from inside a function - the
// path where there is no `this` to read the member through, so the declared
// type is the answer ([dcl.type.decltype]).
extern "C" int printf(const char*, ...);

struct Digits {
  typedef int  value_type;
  using        ptr_type = int*;
  int          v;
};
Digits gd;

template <class T>
struct Bag {
  T           items[4];
  int         n;
  typedef T   value_type;
  typedef long size_type;
};

// The census shape: `typename decltype(member)::nested` inside a class
// template, with the member declared first.  `Bag<T>` itself is an instance
// built while `User<int>` is replayed from inside `main`.
template <class T>
struct User {
  Bag<T> bag;
  using  size_type = typename decltype(bag)::size_type;
  struct Pair { size_type first; size_type last; };
  size_type count() { return bag.n; }
};

// A non-template class at namespace scope, with a typedef member and a
// `using`-alias member: both name nested types of the data member's type.
struct Holder {
  Digits d;
  using value_type = typename decltype(d)::value_type;
  using ptr_type   = typename decltype(d)::ptr_type;
  value_type get() { return d.v; }
};

int main() {
  User<int> u;
  u.bag.n = 3;
  u.bag.items[0] = 11;
  User<int>::Pair r;
  r.first = 2;
  r.last = 5;
  Holder h;
  h.d.v = 7;
  decltype(gd)::value_type from_global = 4;
  int local = 6;
  decltype(local) copy = local;
  printf("%ld %d %d %d %d %d\n", (long)u.count(), (int)(r.last - r.first),
         u.bag.items[0], (int)h.get(), from_global, copy);
  return 0;
}
