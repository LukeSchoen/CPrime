// An explicit qualifier can name a function in the anonymous namespace nested
// in the same namespace while that namespace block is still open.
#include <cstdio>

namespace outer {
namespace impl {
namespace {

int helper() {
  return 7;
}

int caller() {
  return impl::helper();
}

}
}
}

int main() {
  printf("%d\n", outer::impl::caller());
  return outer::impl::caller() == 7 ? 0 : 1;
}
