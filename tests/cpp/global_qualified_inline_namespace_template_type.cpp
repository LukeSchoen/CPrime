namespace lib {
inline namespace v1 {
namespace detail {
template<class T> struct tag { typedef T type; };
}
}
}

namespace lib {
inline namespace v1 {
template<class T>
class holder {
 public:
  using tagged = ::lib::detail::tag<holder>;
  typedef tagged::type self_type;
  T value;
};
}
}

int main() {
  lib::holder<int> first;
  first.value = 3;
  lib::holder<int>::self_type second = first;
  return second.value == 3 ? 0 : 1;
}
