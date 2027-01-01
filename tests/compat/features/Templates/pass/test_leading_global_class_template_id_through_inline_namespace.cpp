/* A class member whose declarator names a leading-`::` class-template-id that
   enters an inline namespace the spelling does not write down has to resolve
   against the namespace the inline namespace really is.  Here
   `::lib::detail::tag` is the `tag` of `lib::v1::detail`, and the member alias
   is only read when the enclosing class template is instantiated; replaying
   the body joined the parts as written (`__cpc_ns_lib_detail_tag`), which no
   declaration ever publishes, so the alias was left half-read and the member
   loop reported `';' expected (got '<')` - the exact `nlohmann/json.hpp:19343`
   `using lexer = ::nlohmann::detail::lexer_base<basic_json>;` failure.  A
   purely relative target, a fully spelled namespace and a target in a
   namespace without an inline one all already resolved. */
// EXPECT_EXIT: 0

namespace lib { inline namespace v1 { namespace detail {

template<class T> struct tag { typedef T type; };

}}}

namespace lib { inline namespace v1 {

template<class T>
class holder
{
  public:
    using tagged = ::lib::detail::tag<holder>;
    typedef tagged::type self_type;
    T value;
};

}}

int main()
{
  lib::holder<int> first;
  first.value = 3;
  lib::holder<int>::self_type second = first;
  return second.value == 3 ? 0 : 1;
}
