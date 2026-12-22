// A pack-expanded placement initializer for an aggregate uses no constructor:
// an empty pack value-initializes the object, and one same-type pack element
// copies it through the implicit copy constructor.
extern "C" int printf(const char*, ...);

struct Entry {
  int key;
  int value;
};

template <class T>
struct Box {
  T key;
  T value;
};

template <class T>
T&& forward_to(T& value) { return static_cast<T&&>(value); }

template <class T, class... Args>
void construct(T* target, Args&&... args) {
  new (target) T(forward_to<Args>(args)...);
}

int main() {
  Entry zero;
  for (unsigned i = 0; i < sizeof(zero); ++i) ((unsigned char*)&zero)[i] = 0x55;
  construct(&zero);

  Entry source = {3, 4};
  Entry copy;
  construct(&copy, source);

  Box<int> boxed_source = {5, 6};
  Box<int> boxed_copy;
  construct(&boxed_copy, boxed_source);
  printf("%d %d %d %d %d %d\n", zero.key, zero.value, copy.key, copy.value,
         boxed_copy.key, boxed_copy.value);
  return 0;
}
