/* A class member alias whose target ends in a nested template-id, read from
   the body that is replayed for the instantiation.  The member is rewritten
   into the typedef spelling the replay compiles, and the saved `>>` is one
   token standing for two closes: writing it as a single close left the inner
   argument list without its `>`, and the outer list then reported `'>'
   expected after template argument ... (got <the member name>)` - the exact
   `nlohmann/json.hpp:19388`
   `using initializer_list_t =
   std::initializer_list<detail::json_ref<basic_json>>;` failure.

   The same alias with the inner close written apart (`ref<T> >`) always
   compiled, so the defect is the rewrite's handling of the collapsed pair
   rather than the type-id itself; a field of the same type and a plain class's
   member alias were green too, because only the replayed body takes the
   rewrite.  A namespace-qualified outer name is what makes the rewrite run
   eagerly, which is why the consumer's line is the shape that reported it. */

template<class T> struct ref { T *target; };
template<class T> struct list { T *first; };

template<class T>
struct holder
{
  using tagged = list<ref<holder>>;       /* the collapsed pair */
  using spaced = list<ref<holder> >;      /* the same alias written apart */
  T value;
};

/* A parameter of exactly `list<ref<holder<int> > >` accepts the alias's
   object, so `tagged` has to name the whole nested template-id. */
void takes(list<ref<holder<int> > > *value) { value->first->target->value = 5; }

/* The consumer's own spelling: an inline namespace, a leading-`::` inner
   class-template-id, and the closes written together. */
namespace stdx { template<class T> struct first_list { int marker; }; }

namespace lib { inline namespace abi_v1 { namespace detail {

template<class T> struct json_ref { int marker; };

}}}

namespace lib { inline namespace abi_v1 {

template<class T>
struct basic_json
{
  using initializer_list_t
      = stdx::first_list<::lib::detail::json_ref<basic_json>>;
  T value;
};

}}

int main()
{
  holder<int> item;
  item.value = 0;
  ref<holder<int> > ref_item;
  ref_item.target = &item;

  holder<int>::tagged nested;
  nested.first = &ref_item;
  takes(&nested);
  if (item.value != 5)
    return 1;

  holder<int>::spaced other;
  other.first = &ref_item;
  if (other.first != nested.first)
    return 2;

  lib::basic_json<int> json;
  json.value = 7;
  lib::basic_json<int>::initializer_list_t args;
  args.marker = json.value;
  return args.marker == 7 ? 0 : 3;
}
