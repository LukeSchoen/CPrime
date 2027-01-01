// EXPECT_EXIT: 0
/* The runtime <memory> published std::allocator but not C++11's
   std::allocator_traits, so nlohmann/json.hpp:19438
   `using pointer = typename std::allocator_traits<allocator_type>::pointer;`
   stopped with `';' expected (got '<')`: the member-alias reader ends the alias
   at the qualified template-id's name when that name is not declared, and the
   alias is read again from the class body replayed for the instantiation.
   json.hpp then allocates, constructs, destroys and deallocates through the
   traits (json.hpp:19603-19606), which is what the traits' static operations
   here exercise. */
#include <memory>
#include <cstddef>

template<class T>
struct Box
{
  using allocator_type = std::allocator<T>;
  using pointer = typename std::allocator_traits<allocator_type>::pointer;
  using const_pointer = typename std::allocator_traits<allocator_type>::const_pointer;
  typedef std::allocator_traits<allocator_type> traits;

  static pointer make(T value)
  {
    allocator_type alloc;
    pointer p = traits::allocate(alloc, 1);
    traits::construct(alloc, p, value);
    return p;
  }
  static T peek(const_pointer p) { return *p; }
  static void drop(pointer p)
  {
    allocator_type alloc;
    traits::destroy(alloc, p);
    traits::deallocate(alloc, p, 1);
  }
};

int main()
{
  Box<int>::pointer p = Box<int>::make(7);
  int value = Box<int>::peek(p);
  Box<int>::drop(p);
  if (value != 7) return 1;

  typedef std::allocator_traits<std::allocator<int> > traits;
  std::allocator<int> alloc;
  if (traits::max_size(alloc) == 0) return 2;
  std::allocator<int> copy = traits::select_on_container_copy_construction(alloc);
  traits::rebind_alloc<char> rebound;
  traits::rebind_traits<char> rebound_traits;
  (void)copy;
  (void)rebound;
  (void)rebound_traits;
  return 0;
}
