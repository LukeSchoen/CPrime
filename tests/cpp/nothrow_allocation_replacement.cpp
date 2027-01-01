#include <new>

int calls;

void* operator new(unsigned long long) {
  ++calls;
  throw 7;
}

int main() {
  void* scalar = ::operator new(8, std::nothrow);
  void* array = ::operator new[](16, std::nothrow);
  return scalar == 0 && array == 0 && calls == 2 ? 0 : 1;
}
