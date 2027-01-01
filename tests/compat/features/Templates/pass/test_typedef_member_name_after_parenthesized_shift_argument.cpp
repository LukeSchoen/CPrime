/* A class template's body replay writes the instantiated name for each member
   typedef it declares, so it has to find that typedef's declared name.  The
   scan counted every `>` as a template-argument-list closer, so the `>`
   operator in
   `conditional<(sizeof(TargetChar) > sizeof(SourceChar)), TargetChar,
   SourceChar>::type` closed the conditional's list early; the
   template-parameter spelling after the operator was then taken for the
   declared name and published as a member of the enclosing specialization.
   The body replay reported `widest_char<...>::SourceChar undeclared`, which
   is the floor boost's lexical_cast_stream_traits::char_type reached through
   boost/lexical_cast/detail/widest_char.hpp.  The scan now counts angles only
   outside parentheses, brackets and braces. */
// EXPECT_EXIT: 0

template <bool B, class T, class F>
struct conditional
{
  typedef T type;
};

template <class TargetChar, class SourceChar>
struct widest_char
{
  /* The parenthesized comparison's `>` is an operator, not a list closer. */
  typedef typename conditional<
      (sizeof(TargetChar) > sizeof(SourceChar)), TargetChar, SourceChar
  >::type type;
};

template <class Target>
struct stream_traits
{
  typedef char src_char_t;
  typedef char target_char_t;
  /* The arguments are the enclosing specialization's own member typedefs,
     exactly as boost's lexical_cast_stream_traits spells them. */
  typedef typename widest_char<target_char_t, src_char_t>::type char_type;
};

int main()
{
  /* Both arguments are `char`, so the instance must be complete and name
     `char`. */
  return sizeof(stream_traits<int>::char_type) == sizeof(char) ? 0 : 1;
}
