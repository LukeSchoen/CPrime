// A pack-expanded scalar placement initializer is a value, not a type name:
// `new (p) T(forward<Ts>(args)...)` must expand the same way a constructor
// argument list does when T is int or char.
extern "C" int printf(const char*, ...);

template <class T>
T&& forward_to(T& value) { return static_cast<T&&>(value); }

template <class T, class... Args>
void construct(T* target, Args&&... args) {
  new (target) T(forward_to<Args>(args)...);
}

int main() {
  int i[1];
  char c[1];
  construct(i, 7);
  construct(c, 'x');
  printf("%d %c\n", i[0], c[0]);
  return 0;
}
