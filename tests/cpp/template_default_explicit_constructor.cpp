template<class T>
class Boxed {
 public:
  explicit Boxed(int value = 0) : value_(value) {}
  int value() const { return value_; }

 private:
  int value_;
};

template<class T>
int use_default(Boxed<T> target = 0) {
  return target.value();
}

int main() {
  return use_default<int>() == 0 ? 0 : 1;
}
