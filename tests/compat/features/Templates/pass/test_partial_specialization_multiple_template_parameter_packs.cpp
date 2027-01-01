/* A class template partial specialization may declare more than one template
   parameter pack when each is deduced from the pattern's argument list
   (`template<template<class...> class L1, class... T1, template<class...>
   class L2, class... T2> struct append_impl<L1<T1...>, L2<T2...>>`), which is
   boost::mp11's `mp_append_impl` shape.  Only the last pack was remembered, so
   the first pack's spelling `T1...` was read as an ordinary single argument
   and the pattern never matched: the instance published no `type` and the
   qualified use reported `nested template type member '...::type' must be a
   typedef`.  Each pack binds its own argument list, so the concatenated body
   (`L1<T1..., T2...>`) keeps the two lists apart rather than overlapping them,
   an empty pack contributes nothing, and a fixed parameter may follow a pack. */
// EXPECT_EXIT: 0

template<class... T> struct List {};

template<class A, class B> struct append_impl
{
};

template<template<class...> class L1, class... T1,
         template<class...> class L2, class... T2>
struct append_impl<L1<T1...>, L2<T2...> >
{
  using type = L1<T1..., T2...>;
};

/* A fixed parameter may follow a pack (`Impl<L1<T1...>, L2<X>>`). */
template<class A, class B> struct tail_impl
{
};

template<template<class...> class L1, class... T1,
         template<class...> class L2, class X>
struct tail_impl<L1<T1...>, L2<X> >
{
  using type = L1<T1...>;
};

template<class T> struct size_of;
template<class... T> struct size_of<List<T...> >
{
  enum { value = sizeof...(T) };
};

typedef append_impl<List<int>, List<char> >::type two_lists;
static_assert(size_of<two_lists>::value == 2, "one element from each list");

typedef append_impl<List<int, char>, List<short> >::type three_elements;
static_assert(size_of<three_elements>::value == 3, "concatenated lists");

typedef append_impl<List<>, List<char> >::type empty_first;
static_assert(size_of<empty_first>::value == 1, "an empty pack adds nothing");

typedef append_impl<List<>, List<> >::type both_empty;
static_assert(size_of<both_empty>::value == 0, "both packs empty");

typedef tail_impl<List<char, short, int>, List<double> >::type fixed_tail;
static_assert(size_of<fixed_tail>::value == 3, "pack before a fixed parameter");

/* A pack parameter's own count is visible in the specialization body. */
template<class A, class B> struct count_impl
{
};

template<template<class...> class L1, class... T1,
         template<class...> class L2, class... T2>
struct count_impl<L1<T1...>, L2<T2...> >
{
  enum { first = sizeof...(T1), second = sizeof...(T2) };
};

static_assert(count_impl<List<int, char>, List<short> >::first == 2, "first count");
static_assert(count_impl<List<int, char>, List<short> >::second == 1, "second count");

int main()
{
  return 0;
}
