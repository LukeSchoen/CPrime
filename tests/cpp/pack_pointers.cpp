// A *pointer* parameter pack: T*... values and const T*....  The element
// shape is a pointer, so each element of the deduced pack is the pointee and the
// parameter list expands to one pointer parameter per element.  The pack passes
// on whole as another call's argument list.
extern "C" int printf(const char*, ...);

int add3(int* a, char* b, double* c) { return (int)(*a + *b + *c); }

template<class... T> int count(T*... values) { return sizeof...(T); }
template<class... T> int forward_sum(T*... values) { return add3(values...); }
template<class... T> int ccount(const T*... values) { return sizeof...(T); }
template<class T> T pick(T* p) { return *p; }

int main() {
  int a = 1; char b = 2; double c = 3;
  printf("%d %d %d\n", count(&a), count(&a, &b), count(&a, &b, &c));
  printf("%d\n", count());
  printf("%d\n", forward_sum(&a, &b, &c));
  printf("%d\n", ccount(&a, &b));
  printf("%d\n", (int)pick(&a));
  return 0;
}
