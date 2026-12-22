// A C++ standard header included from a C-linkage block must restore C++
// linkage for its namespace and inline functions while keeping its own
// explicit extern "C" declarations as C.
extern "C" {
#include <cmath>
}

int main()
{
  return std::sqrt(9.0) == 3.0 && ::ceil(1.2) == 2.0 ? 0 : 1;
}
