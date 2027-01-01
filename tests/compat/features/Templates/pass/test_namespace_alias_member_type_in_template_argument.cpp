/* A namespace-qualified template type argument that leaves the namespace at a
   class type has to resolve the member against that class.  `std::string` is
   an alias of `basic_string<char>`, so `std::string::const_iterator` is a
   member of the specialization the alias names; the argument parser instead
   folded the whole chain into one joined name (`__cpc_ns_std_string_
   const_iterator`) that no declaration ever publishes.  Every replay that
   substituted that argument then failed to find a type there: boost::
   tokenizer's `template<class Func, class Iterator = std::string::
   const_iterator, class Type = std::string> struct tokenizer { typedef
   Iterator iterator; }` reported `',' expected (got '<class>__iterator')`
   from the class body it replayed.  The same type spelled through the
   specialization (`std::basic_string<char>::const_iterator`) also became a
   distinct template argument, so one type named one specialization twice.  A
   namespace-scope alias of any class template instance is affected the same
   way (`aliased::holder_int::const_iterator`); a directly named class
   (`n::S::member`) and a global-scope alias already resolved. */
// EXPECT_EXIT: 0

#include <string>

/* The consumer shape: a default template argument naming a member type of a
   specialization reached through an alias, consumed by a member typedef. */
template<class Func, class Iterator = std::string::const_iterator,
         class Type = std::string>
struct tokenizer
{
  typedef Iterator iter;
  typedef iter iterator;
  tokenizer(Iterator first, Iterator last) { (void)first; (void)last; }
};

typedef tokenizer<int> tokenizer_int;
typedef tokenizer_int::iterator tokenizer_iterator;

/* The same shape without the runtime: a namespace-scope alias of a class
   template instance, then one of its member types in a template argument. */
namespace aliased
{
  template<class T> struct holder { typedef T* const_iterator; };
  typedef holder<int> holder_int;
}

template<class A, class B> struct wrapper { typedef B type; };
typedef wrapper<char, aliased::holder_int::const_iterator> wrapping;

/* The two spellings of one type must select one specialization. */
template<class T, class U> struct same_type { enum { value = 0 }; };
template<class T> struct same_type<T, T> { enum { value = 1 }; };

typedef same_type<std::string::const_iterator,
                  std::basic_string<char>::const_iterator> string_iterators;

int main()
{
  const std::string source("a,b,c");
  tokenizer_int tokens(source.begin(), source.end());
  tokenizer_iterator at = source.begin();
  wrapping::type number_pointer = 0;
  if (at != source.begin()) return 1;
  if (string_iterators::value != 1) return 2;
  if (sizeof(number_pointer) != sizeof(int*)) return 3;
  (void)tokens;
  return 0;
}
