/* A class template's body may spell its own specialization as the class-name
   of a pointer-to-member declarator inside a typedef:

     typedef safe_bool<IteratorT iterator_range_base<IteratorT, TraversalTag>::*>
       safe_bool_t;

   (boost/range/iterator_range_core.hpp:172, reached from
   boost/date_time/date_parsing.hpp's offset tokenizer).  Replaying that body
   for a concrete specialization rewrote the self template-id as the elaborated
   type-specifier `struct <instance>` wherever it appeared, but a type-specifier
   cannot stand in the class-name position of a pointer-to-member declarator, so
   the replayed argument list stopped with

     '>' expected after template argument '__cpc_template_type_const_uchar_ptr'
       opened near line 172 (got 'struct')

   (and `qualified class name expected` when the member type was spelled by a
   builtin).  The elaborated spelling belongs only where the rewritten id
   starts a type; the other positions keep the plain class name. */
// EXPECT_EXIT: 0

struct tag
{
};

template <class T>
struct safe_bool
{
  typedef T *unspecified_bool_type;
};

template <class IteratorT, class TraversalTag>
struct iterator_range_base : tag
{
  typedef safe_bool<IteratorT iterator_range_base<IteratorT, TraversalTag>::*> safe_bool_t;
  typedef iterator_range_base<IteratorT, TraversalTag> type;
  typedef typename safe_bool_t::unspecified_bool_type unspecified_bool_type;
};

/* The member type spelled by a synthesized type token and by a builtin both
   reach the same replayed class-name. */
iterator_range_base<const unsigned char *, int> pointer_argument;
iterator_range_base<int, tag>::unspecified_bool_type builtin_argument;

int main()
{
  return 0;
}
