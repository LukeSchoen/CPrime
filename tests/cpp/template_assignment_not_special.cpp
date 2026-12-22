// A function template named operator= is never the implicitly-declared copy
// assignment operator.  Defaulted assignment of a containing class must walk
// the members instead of calling the never-defined primary template.
extern "C" int printf(const char*, ...);

template <typename T>
struct Vec {
  T x;
  Vec(T value = 0) : x(value) {}
  template <typename U>
  Vec<T>& operator=(const Vec<U>& other) {
    x = (T)other.x;
    return *this;
  }
};

struct Box {
  Vec<double> v;
};

int main() {
  Vec<double> from_float(1.5);
  Vec<float> other(6.25f);
  from_float = other;

  Box left;
  Box right;
  left.v.x = 2.0;
  right.v.x = 9.25;
  left = right;

  printf("%.2f %.2f\n", left.v.x, from_float.x);
  return left.v.x == 9.25 && from_float.x == 6.25 ? 0 : 1;
}
