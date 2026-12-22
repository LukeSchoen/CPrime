// `Class<T>::member` in sizeof may be a non-static data member rather than a
// nested type.  A failed type-id probe must fall back to the unevaluated
// expression path instead of rejecting the valid sizeof expression.
extern "C" int printf(const char*, ...);

template <class T>
struct Holder {
  int values[3];
};

template <class T>
int arraySize() {
  return (int)sizeof(Holder<T>::values);
}

int main() {
  printf("%d\n", arraySize<int>());
  return arraySize<int>() == 12 ? 0 : 1;
}
