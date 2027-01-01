/* `T x(y())` is a declaration of an object with a functional-cast initializer
   whenever the parenthesized text is not a parameter list, and a qualified
   static member function is not a type, so `y` being one forces the object
   reading.  boost/date_time's `convert_to_lower` opens with exactly
   `const std::locale loc(std::locale::classic());`, and `classic` is a static
   member function of the runtime's locale.  Reading that line as a parameter
   list is what the consumer probe stopped on. */
// EXPECT_EXIT: 0
#include <locale>
#include <string>

std::string convert_to_lower(std::string inp)
{
  const std::locale loc(std::locale::classic());
  for (std::string::size_type i = 0; i < inp.size(); ++i)
    inp[i] = std::tolower(inp[i], loc);
  return inp;
}

int main()
{
  if (convert_to_lower("AbC1") != "abc1")
    return 1;
  if (!std::use_facet<std::ctype<char> >(std::locale::classic())
           .is(std::ctype_base::alpha, 'a'))
    return 2;
  const std::locale copy(std::locale::classic());
  if (!copy.has<std::ctype<char> >())
    return 3;
  return 0;
}
