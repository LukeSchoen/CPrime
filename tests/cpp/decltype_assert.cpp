// `static_assert` is evaluated at compile time, and `decltype` is the type its
// operand would have - including a member call on a class template.
extern "C" int printf(const char*, ...);

template <class T>
struct Box {
  T v;
  Box(T x) { v = x; }
  T get() { return v; }
};

static_assert(sizeof(int) == 4, "int is four bytes");
static_assert(sizeof(double) == 8);

// A `static_assert` is also a *statement*, and its condition may be a constant
// that a trait carries: `value` is inherited from the base the trait derives
// from, which is how every trait in the standard library is written.
template <bool B> struct constant { static const bool value = B; };
template <class T, class U> struct same : constant<false> {};
template <class T> struct same<T, T> : constant<true> {};

// The `noexcept` operator is a `bool` constant: true when nothing in its operand
// can throw.  Arithmetic never can; an allocation can; a call to a function
// whose type carries the specifier cannot.
struct Trivial { int a; };
static_assert(noexcept(1 + 2), "arithmetic does not throw");
static_assert(!noexcept(new int), "an allocation can throw");
static_assert(noexcept(Trivial()), "an implicit constructor of a trivial class");

int risky(int v) { return v; }
int safe(int v) noexcept { return v; }

// An operand that is *unevaluated* cannot make the enclosing query throw:
// `noexcept(sizeof(f()))` is true however `f` is declared.
static_assert(noexcept(sizeof(risky(1))), "a sizeof operand is unevaluated");
static_assert(!noexcept(risky(2)), "a call to a throwing function is not");
static_assert(noexcept(safe(3)), "a noexcept function is");

// A temporary's destructor and a `delete` are part of what the expression can
// throw, and a destructor's specification is *inferred* even when it is written
// without one: `~T() {}` over an `int` is non-throwing, over a member whose
// destructor throws it is not.
struct Quiet { int v; ~Quiet() {} };
struct Loud { ~Loud() noexcept(false) {} };
struct HoldsLoud { Loud m; ~HoldsLoud() {} };
struct Poly { virtual ~Poly() {} };
struct PolyD : Poly {};
static_assert(noexcept(Quiet()), "a non-throwing destructor");
static_assert(!noexcept(Loud()), "a temporary whose destructor throws");
static_assert(!noexcept(HoldsLoud()), "an inferred destructor over a throwing member");
static_assert(noexcept(delete (int*)0), "deleting a scalar");
static_assert(noexcept(dynamic_cast<PolyD*>((Poly*)0)), "a pointer cast");
static_assert(!noexcept(dynamic_cast<PolyD&>(*(Poly*)0)), "a reference cast");

int g = 7;
decltype(g) h = 3;

int main() {
  int x = 5;
  decltype(x) y = x * 2;
  Box<int> b(9);
  decltype(b.get()) z = b.get() + 1;
  static_assert(sizeof(int) == 4);
  static_assert(sizeof(long long) == 8, "long long is eight bytes");
  static_assert(same<int, int>::value, "an inherited constant");
  static_assert(!same<int, long>::value, "and its negative");
  Trivial t; t.a = 2;
  static_assert(noexcept(t = Trivial()), "a trivial assignment");
  Loud* loud = 0;
  static_assert(!noexcept(delete loud), "deleting through a throwing destructor");
  printf("%d %d %d %d %d\n", y, z, h, g,
         (int)noexcept(y + z) + (int)!noexcept(new int));
  return y;
}
