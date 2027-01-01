/* A `::`-qualified static member function is a value, and class-scope lookup
   reaches it through base classes.  The nested-type walk behind parse_btype
   and the paren-led cast probe only recognized a member the class declares in
   its own body, so an inherited one consumed the `::` qualifier and the name
   was reported as a nested type that must be a typedef (or, when the walk was
   a probe, the qualifier was lost and the call read as undeclared).  This is
   the shape boost/date_time/gregorian/formatters_limited.hpp:35 reaches with
   `switch (format_type::month_format())` over
   `boost::date_time::iso_format<char>`, whose `month_format` is inherited from
   `iso_format_base<char>`. */

namespace d
{
  template <class charT>
  class iso_format_base
  {
  public:
    static int month_format() { return 0; }
  };

  template <class charT>
  class iso_format : public iso_format_base<charT>
  {
  };
}

namespace p
{
  struct base
  {
    static int month_format() { return 0; }
  };

  struct derived : base
  {
  };
}

template <class format_type>
class month_formatter
{
public:
  static int format_month()
  {
    switch (format_type::month_format())
    {
      case 0:
        return 0;
    }
    return 1;
  }
};

int main()
{
  if (month_formatter<d::iso_format<char> >::format_month() != 0)
    return 1;
  /* The same qualified name reached outside a replayed template body. */
  int value = (p::derived::month_format());
  return value;
}
