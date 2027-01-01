/* A class member alias whose type-id nests the class's own template-id *with
   its arguments* as the innermost argument of another template-id, with the
   two closes written together.  The body replayed for the instantiation runs
   the bulk rewrite that replaces the injected self-id `holder<T>` with the
   concrete class name, and `template_self_id_close` accepted the collapsed
   `>>` (TOK_SAR, spelled '>') as the single close of that self-id and skipped
   the whole token, so the list enclosing it lost its `>` too.  The rebuilt
   declaration then read the member's own name as the next template argument -
   the function-pointer spelling reported `';' expected (got '(')` on the
   alias's own line, the plain spelling `'>' expected after template argument
   ... (got <the member name>)`, and the typedef spelling the same `'>'`
   report.  The same alias with the inner close written apart (`ref<holder<T>
   >`) always compiled, because the two closes then arrive as separate tokens
   and only one is the self-id's.

   The repair reports the collapsed pair from `template_self_id_close` and
   leaves the second close in each of the three rewrite paths. */
// EXPECT_EXIT: 0

template <class T> struct ref { T *target; };

template <class T>
struct holder
{
  using plain = ref<holder<T>>;              /* the reported shape */
  using callback = void (*)(ref<holder<T>>); /* the function-pointer spelling */
  typedef ref<holder<T>> legacy;             /* the typedef spelling */
  using spaced = ref<holder<T> >;            /* the same alias written apart */
  T value;
};

/* A parameter of exactly `ref<holder<int> >` accepts the aliases' objects, so
   each alias has to name the whole nested template-id. */
void takes(ref<holder<int> > *value) { value->target->value = 9; }

int main()
{
  holder<int> item;
  item.value = 0;

  holder<int>::plain nested;
  nested.target = &item;
  takes(&nested);
  if (item.value != 9)
    return 1;

  holder<int>::spaced other;
  other.target = &item;
  if (other.target != nested.target)
    return 2;

  holder<int>::legacy third;
  third.target = &item;
  if (third.target != nested.target)
    return 3;

  return 0;
}
