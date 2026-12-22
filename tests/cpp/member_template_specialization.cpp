// An explicit specialization of a member function template declared out of
// class is the function a matching call selects, not another replay of the
// primary template.
extern "C" int printf(const char*, ...);

struct Owner {
  template <class T>
  int add(const T* value);
};

template <class T>
int Owner::add(const T* value) {
  return (int)*value;
}

template <>
inline int Owner::add<float>(const float* value) {
  return (int)*value + 10;
}

int main() {
  float f = 2.0f;
  int i = 2;
  Owner owner;
  printf("%d %d\n", owner.add(&f), owner.add(&i));
  return 0;
}
