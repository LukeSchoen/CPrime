#include <typeinfo>

int effects;
int bump() {
  ++effects;
  return 4;
}

int main() {
  if (typeid(bump()) != typeid(int) || effects != 0) return 1;
  if (typeid(int).hash_code() != typeid(const int&).hash_code()) return 2;
  return 0;
}
