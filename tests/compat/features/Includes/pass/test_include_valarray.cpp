// EXPECT_EXIT: 0
// <valarray> did not exist, so `#include <valarray>` reported `include file
// 'valarray' not found`; nlohmann/json.hpp:170 includes it and its
// from_json/to_json pair uses resize/size/operator[]/begin/end, pybind11's
// stl.h:22 includes it and its array_caster uses size/resize/operator[] and
// range-for, and json.hpp's valarray code reaches the elements through
// std::begin/std::end as well.  The whole [template.valarray] surface - the
// member and free operators, the element operations and the slice, gslice,
// mask and indirect accessors - is covered here.
#include <valarray>
#include <algorithm>
#include <cstddef>

static int bump(int value)
{
  return value + 1;
}

int main()
{
  // json.hpp's from_json shape: resize, then write through std::begin.
  std::valarray<int> loaded;
  loaded.resize(3);
  std::valarray<int> source(1, 4);
  std::transform(source.begin(), source.end(), std::begin(loaded),
                 [](int value) { return value * 2; });
  for (std::size_t i = 0; i < loaded.size(); ++i)
    if (loaded[i] != 2) return 1;

  // pybind11's array_caster shape: size, resize, element write, range-for.
  const std::size_t wanted = 3;
  std::valarray<int> value;
  if (value.size() != wanted) value.resize(wanted);
  std::size_t counter = 0;
  for (std::size_t i = 0; i < wanted; ++i) value[counter++] = (int)i;
  int seen = 0;
  for (const int element : value) seen += element;
  if (seen != 3) return 2;
  if (std::end(value) - std::begin(value) != 3) return 3;

  // Copy, move, assignment, element operations and element-wise operators.
  std::valarray<int> copy(value);
  if (copy.size() != 3 || copy.sum() != 3 || copy.min() != 0 || copy.max() != 2) return 4;
  value += 1;
  if (value[0] != 1 || value[2] != 3) return 5;
  value = 7;
  if (value[0] != 7 || value[2] != 7) return 6;
  value = {4, 5, 6};
  if (value.sum() != 15) return 7;
  std::valarray<int> doubled = value * 2;
  if (doubled[0] != 8 || doubled[2] != 12) return 8;
  std::valarray<int> sum = doubled + value;
  if (sum[1] != 15) return 9;
  std::valarray<bool> above = sum > 12;
  if (above.size() != 3 || !above[2] || above[0]) return 10;
  if (value.apply(bump)[0] != 5) return 11;

  // shift and cshift move and rotate.
  std::valarray<int> rotated = value.shift(1);
  if (rotated[0] != 5 || rotated[2] != 0) return 12;
  rotated = value.cshift(-1);
  if (rotated[0] != 6 || rotated[1] != 4) return 13;

  // The slice accessor writes through and reads back.
  std::valarray<int> slotted(0, 8);
  for (int i = 0; i < 8; ++i) slotted[i] = i;
  slotted[std::slice(1, 3, 2)] = 9;
  if (slotted[1] != 9 || slotted[3] != 9 || slotted[5] != 9 || slotted[2] != 2) return 14;
  std::valarray<int> picked = slotted[std::slice(1, 3, 2)];
  if (picked.size() != 3 || picked[0] != 9) return 15;

  // The mask accessor selects and assigns element-wise.
  std::valarray<bool> keep = (slotted == 9);
  std::valarray<int> masked = slotted[keep];
  if (masked.size() != 3) return 16;
  slotted[keep] = 4;
  if (slotted[1] != 4 || slotted[3] != 4 || slotted[0] != 0) return 17;

  // The indirect accessor indexes by position list.
  std::valarray<std::size_t> indices(2);
  indices[0] = 0;
  indices[1] = 7;
  slotted[indices] = 5;
  if (slotted[0] != 5 || slotted[7] != 5 || slotted[2] != 2) return 18;

  // The gslice accessor walks the multidimensional index sequence.
  std::valarray<std::size_t> sizes(2), strides(2);
  sizes[0] = 2; sizes[1] = 2;
  strides[0] = 4; strides[1] = 1;
  std::valarray<int> strided(0, 8);
  for (int i = 0; i < 8; ++i) strided[i] = i;
  strided[std::gslice(1, sizes, strides)] = 8;
  if (strided[1] != 8 || strided[2] != 8 || strided[5] != 8 || strided[6] != 8) return 19;
  std::valarray<int> gathered = strided[std::gslice(1, sizes, strides)];
  if (gathered.size() != 4 || gathered[3] != 8) return 20;

  // abs and swap close the synopsis.
  std::valarray<int> signed_values = {3, -4, 5};
  if (abs(signed_values)[1] != 4) return 21;
  swap(value, signed_values);
  if (value[1] != -4 || signed_values[0] != 4) return 22;
  return 0;
}
