/* A class member alias whose type-id carries a shift operator in a constant
   template argument, read from the body that is replayed for the
   instantiation.  The replay rewrites the member into the typedef spelling it
   compiles and rebuilds the type-id token by token, and a saved `>>` or `<<`
   is one token standing either for two brackets or for the shift operator of
   the same spelling.  Splitting the shift into two brackets wrote the argument
   as `(8 > > 1)` and reported `expression expected before '>'` on the alias's
   own line, the `nlohmann/json.hpp` member-alias floor behind the closing
   angle: the rebuild now remembers the paren and bracket depth each angle list
   opened at, so a pair at a deeper depth is the shift while the pair at its
   own list's depth is still two closes. */
// EXPECT_EXIT: 0

template <int N> struct value_holder { static const int value = N; };

template <class T> struct ref { T *target; };
template <class T> struct list { T *first; };

template <class T>
struct holder
{
  using shifted_right = value_holder<(8 >> 1)>;   /* the reported shape */
  using shifted_left = value_holder<(3 << 2)>;    /* the `<<` mirror */
  using closed = list<ref<holder>>;               /* a real collapsed pair */
  T value;
};

/* A parameter of exactly `list<ref<holder<int> > >` accepts `closed`'s
   object, so `closed` has to name the whole nested template-id. */
void takes(list<ref<holder<int> > > *value) { value->first->target->value = 6; }

int main()
{
  holder<int> item;
  item.value = 3;
  if (holder<int>::shifted_right::value != 4)
    return 1;
  if (holder<int>::shifted_left::value != 12)
    return 2;

  ref<holder<int> > reference;
  reference.target = &item;
  holder<int>::closed nested;
  nested.first = &reference;
  takes(&nested);
  return item.value == 6 ? 0 : 3;
}
