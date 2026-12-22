// Function types are structurally equal but are not pointer-interned.  Class
// template instances keyed by a function type must still be reused.
#include <type_traits>

template <typename Signature>
struct Holder {
};

static_assert(std::is_same<Holder<long()>, Holder<long()>>::value,
              "equal function-type arguments name one instance");

int main()
{
  return 0;
}
