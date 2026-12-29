// Out-of-line member definitions are applied to instances cached before the
// definition was seen. Emission order must follow creation order rather than a
// pointer-hashed bucket traversal.

template <typename T>
struct Box {
  T value;
  Box(T x);
};

Box<double> box_d(1.0);
Box<long long> box_ll(2);
Box<int> box_i(3);
Box<unsigned long long> box_ull(4);
Box<unsigned> box_u(5);
Box<short> box_s(6);
Box<float> box_f(7.0f);
Box<char> box_c(8);

template <typename T>
Box<T>::Box(T x) : value(x) {}

int main() { return int(box_i.value - 3); }
