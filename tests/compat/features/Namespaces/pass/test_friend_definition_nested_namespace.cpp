/* A friend declaration names a function through a namespace reached from an
   enclosing one (`detail::convert` inside `namespace outer`), and the
   function is defined later in that namespace.  Replaying the definition's
   body must resolve its unqualified names in `outer::detail`; entering the
   friend owner's namespace instead replaced them with the enclosing one, so
   the class template and the variable of its own namespace were undeclared. */
// EXPECT_EXIT: 0

namespace outer {

namespace detail {

template <class T>
struct box { T value; };

int scale = 3;

}

struct value;

namespace detail { int convert(value const &); }

struct value {
  int n;
  friend int detail::convert(value const &);
};

namespace detail {

int convert(value const & v) {
  box<int> scaled;
  scaled.value = v.n * scale;
  return scaled.value;
}

}

namespace detail { int multiply(value const &, int factor); }

struct wrapper {
  value v;
  friend int detail::multiply(value const &, int);
};

namespace detail {

int multiply(value const & v, int factor) {
  return box<int>{v.n * scale * factor}.value;
}

}

}

int main() {
  outer::value v = { 7 };
  outer::wrapper w = { { 5 } };
  if (outer::detail::convert(v) != 21) return 1;
  if (outer::detail::multiply(w.v, 2) != 30) return 2;
  return 0;
}
