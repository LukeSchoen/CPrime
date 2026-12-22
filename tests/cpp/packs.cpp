// Parameter packs: `template <class... Ts>` and a trailing function parameter
// pack (`Ts... xs`, `Ts&&... xs`) deduced from the call.  The pack is a *list*
// of types, so the declaration written once becomes one parameter per element
// when the template is instantiated, and `xs...` in the body is that whole
// argument list again.
//
// The pack expanded in a *template-argument list* is built: `std::forward<Ts>(xs)
// ...` is the pattern `std::forward<Ts>(xs)` repeated once per element, which is
// how perfect forwarding hands every argument on with its own value category.
// A *fold* is built too: `(xs + ...)` is the pattern `xs` repeated with `+`
// between the elements, and an empty pack is the identity (`(xs && ...)` over no
// arguments is `true`).
//
// Not built yet, and a located diagnostic rather than a wrong answer: *binary*
// folds need a pack on one side only (a pack on *both* sides, and a fold whose
// pattern defines a lambda, are the fences in tests/negative/fold.cpp), and
// class-template packs (`template <class... Ts> struct S` with more than one
// argument) are not built.
#include <cstdio>
#include <utility>

int mul2(int a, int b) { return a * b; }
int add3(int a, int b, int c) { return a + b + c; }

// A pack used as a call's argument list, deduced from the call.
template <class... Ts>
int forward_to_add3(Ts... xs) { return add3(xs...); }

// A forwarding pack: `Ts&&...` keeps each element's value category, which is
// what lets a generic function pass a caller's argument straight through.
template <class... Ts>
int forward_through(Ts&&... xs) { return mul2(xs...); }

// The number of elements, from the type pack and from the parameter pack.
template <class... Ts>
int count_types() { return (int)sizeof...(Ts); }

// Perfect forwarding: each element keeps its value category through the call.
template <class... Ts>
int forward_perfect(Ts&&... xs) { return add3(std::forward<Ts>(xs)...); }

// Folds: a unary right fold, a left fold, a product, and a fold whose *pattern*
// is a call rather than a bare pack name.
template <class... Ts>
int fold_sum(Ts... xs) { return (xs + ...); }

template <class... Ts>
int fold_sum_left(Ts... xs) { return (... + xs); }

template <class... Ts>
int fold_prod(Ts... xs) { return (xs * ...); }

template <class... Ts>
bool fold_all(Ts... xs) { return (xs && ...); }

template <class... Ts>
bool fold_any(Ts... xs) { return (... || xs); }

int twice(int v) { return v * 2; }

template <class... Ts>
int fold_apply(Ts... xs) { return (twice(xs) + ...); }

// Binary folds: `init` on the left (a left fold) and on the right (a right fold),
// including the empty-pack case, which is just the `init`.
template <class... Ts>
int fold_from(int init, Ts... xs) { return (init + ... + xs); }

template <class... Ts>
int fold_to(int init, Ts... xs) { return (xs + ... + init); }

template <class... Ts>
int fold_sub_from(int init, Ts... xs) { return (init - ... - xs); }

template <class... Ts>
int fold_sub_to(int init, Ts... xs) { return (xs - ... - init); }

template <class... Ts>
int count_args(Ts... xs) { return (int)sizeof...(xs); }

// Two written parameters and then the pack: the written ones deduce normally.
template <class T, class... Rest>
int first_plus_count(T first, Rest... rest) {
  return first + (int)sizeof...(rest);
}

// A *member* template with a pack: the same deduction, replayed inside the class.
struct Collector {
  int seen;
  Collector() : seen(0) {}
  template <class... Ts>
  int count(Ts... xs) const { return (int)sizeof...(xs); }
  template <class... Ts>
  int total(Ts... xs) {
    seen = add3(xs...);
    return seen;
  }
};

int main() {
  printf("%d %d\n", forward_to_add3(1, 2, 3), count_args(4, 5));
  printf("%d %d\n", count_args(), count_args(7));
  printf("%d %d\n", forward_through(3, 4), count_types<int, char, long>());
  printf("%d\n", count_types<>());
  int a = 5, b = 6;
  printf("%d\n", forward_through(a, b));
  printf("%d %d\n", forward_perfect(7, 8, 9), forward_perfect(a, b, 1));
  printf("%d %d %d\n", fold_sum(1, 2, 3, 4), fold_sum_left(1, 2, 3, 4),
         fold_prod(2, 3, 4));
  printf("%d %d %d\n", fold_all(true, true) ? 1 : 0, fold_all(true, false) ? 1 : 0,
         fold_all() ? 1 : 0);
  printf("%d %d\n", fold_any(false, false) ? 1 : 0, fold_any(false, true) ? 1 : 0);
  printf("%d\n", fold_apply(1, 2, 3));
  printf("%d %d %d %d\n", fold_from(10, 1, 2, 3), fold_to(100, 1, 2, 3),
         fold_sub_from(10, 1, 2, 3), fold_sub_to(100, 1, 2, 3));
  printf("%d %d\n", fold_from(42), fold_to(42));
  printf("%d %d\n", first_plus_count(10, 1, 2, 3), first_plus_count(20));
  Collector c;
  printf("%d %d %d\n", c.count(1, 2, 3), c.total(2, 3, 4), c.seen);
  return 0;
}
