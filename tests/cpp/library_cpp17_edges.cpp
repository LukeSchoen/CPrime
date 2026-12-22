// C++17 library edges exercised by the compatibility census: byte, allocator
// traits, iterator utilities, weak ownership, limits classification, random
// device/shuffle, and the PMR allocator.
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <memory_resource>
#include <random>
#include <string_view>

struct Object {
  int value;
  Object(int v) : value(v) {}
  ~Object() { value = -1; }
};

template <class C>
unsigned long long view_size(
    std::basic_string_view<C, std::char_traits<C> > const& view) {
  return view.size();
}

int main() {
  std::byte value{7};
  std::byte mask{3};
  std::byte both = value & mask;
  if (std::to_integer<int>(both) != 3) return 1;

  typedef std::allocator_traits<std::allocator<int> > traits;
  std::allocator<int> alloc;
  traits::pointer p = traits::allocate(alloc, 1);
  traits::construct(alloc, p, 9);
  if (*p != 9) return 2;
  traits::destroy(alloc, p);
  traits::deallocate(alloc, p, 1);

  int values[4] = {1, 2, 3, 4};
  std::reverse_iterator<int*> first(values + 4);
  if (*first != 4 || first[1] != 3
      || std::reverse_iterator<int*>(values) - first != 4)
    return 3;

  std::weak_ptr<Object> weak;
  {
    auto owner = std::make_shared<Object>(5);
    weak = owner;
    if (weak.lock()->value != 5) return 4;
  }
  if (!weak.expired()) return 5;

  if (std::numeric_limits<int>::round_style != std::round_toward_zero) return 6;
  if (std::numeric_limits<float>::round_style != std::round_to_nearest) return 7;
  if (std::denorm_present != 1) return 8;

  typedef std::basic_string_view<char, std::char_traits<char> > explicit_type;
  explicit_type explicit_view("hello");
  if (view_size(explicit_view) != 5
      || explicit_type::traits_type::length("abc") != 3) return 9;

  std::pmr::polymorphic_allocator<int> allocator;
  int* block = allocator.allocate(4);
  allocator.deallocate(block, 4);

  std::random_device device;
  std::mt19937 engine(device());
  int shuffled[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  std::shuffle(shuffled, shuffled + 8, engine);
  bool seen[9] = {false, false, false, false, false, false, false, false, false};
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    if (shuffled[i] < 1 || shuffled[i] > 8 || seen[shuffled[i]]) return 10;
    seen[shuffled[i]] = true;
    sum += shuffled[i];
  }
  return sum == 36 ? 0 : 11;
}
