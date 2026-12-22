// The construction and copyability traits, answered by the compiler's own
// predicates: the questions are "is there a constructor for these arguments"
// and "are the special members trivial", which is the overload table and a
// special-member walk, not something a header can rebuild out of partial
// specializations.  `build/mgr-probe9.cpp`'s core is here:
// `std::is_default_constructible<S>`, `!std::is_default_constructible<P>`,
// `std::is_copy_constructible<S>`, `std::is_move_constructible<S>`.
extern "C" int printf(const char*, ...);
#include <type_traits>

struct S { S(); };                    // a written default constructor
struct P { P(int); };                 // no default constructor
struct Agg { int x; };                // an aggregate: implicit everything
struct TrivialCopy { int n; };
struct UserCopy { UserCopy(const UserCopy&); int n; };
struct UserDtor { ~UserDtor(); int n; };
struct Owned { Owned(); Owned(const Owned&); ~Owned(); int *p; };
struct Wrapped {
  Owned owned;
  Wrapped() = default;
  Wrapped(const Wrapped&) = default;
  ~Wrapped() = default;
};
struct Nested { Wrapped wrapped; };
struct OwnedArray { Owned owned[2]; };
struct Polymorphic { virtual void f() {} };
struct VirtualBase : virtual Agg {};

int main() {
  if (!std::is_default_constructible<S>::value) return 1;
  if (std::is_default_constructible<P>::value) return 2;
  if (!std::is_default_constructible<Agg>::value) return 3;
  if (!std::is_copy_constructible<S>::value) return 4;
  // P's copy constructor is implicit (a written `P(int)` does not suppress it),
  // so P *is* copy-constructible - the shape that makes `is_copy_constructible`
  // a question about the special members rather than about the written ctors.
  if (!std::is_copy_constructible<P>::value) return 5;
  if (!std::is_move_constructible<S>::value) return 6;
  if (!std::is_constructible<P, int>::value) return 7;
  if (std::is_constructible<P>::value) return 8;
  if (!std::is_constructible<Agg>::value) return 9;
  if (!std::is_trivially_constructible<Agg>::value) return 10;
  if (std::is_trivially_constructible<S>::value) return 11;
  if (!std::is_trivially_constructible<TrivialCopy, const TrivialCopy&>::value) return 12;
  if (!std::is_trivially_copyable<Agg>::value) return 13;
  if (!std::is_trivially_copyable<S>::value) return 14;
  if (std::is_trivially_copyable<UserCopy>::value) return 15;
  if (std::is_trivially_copyable<UserDtor>::value) return 16;
  if (!std::is_trivially_copyable<int>::value) return 17;
  if (!std::is_pod<Agg>::value) return 18;
  if (std::is_pod<S>::value) return 19;
  if (std::is_pod<P>::value) return 20;
  // The `_v` spellings are variable templates over the same traits.
  if (!std::is_default_constructible_v<S>) return 21;
  if (std::is_default_constructible_v<P>) return 22;
  if (!std::is_trivially_copyable_v<Agg>) return 23;
  if (!std::is_pod_v<Agg>) return 24;
  // A defaulted special member is still non-trivial when a subobject owns a
  // user-provided copy constructor or destructor.  Looking only at this class
  // made clString (and records containing it) look memcpy-copyable.
  if (std::is_trivially_copyable<Wrapped>::value) return 25;
  if (std::is_trivially_copyable<Nested>::value) return 26;
  if (std::is_trivially_copyable<OwnedArray>::value) return 27;
  if (std::is_trivially_copyable<Polymorphic>::value) return 28;
  if (std::is_trivially_copyable<VirtualBase>::value) return 29;
  printf("%d%d%d%d\n", (int)std::is_default_constructible<S>::value,
         (int)std::is_default_constructible<P>::value,
         (int)std::is_trivially_copyable<UserDtor>::value, (int)std::is_pod<Agg>::value);
  return 0;
}
