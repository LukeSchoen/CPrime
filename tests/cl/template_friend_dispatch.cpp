template <typename T>
struct Box {
  T value;

  template <typename U>
  friend int Read(Box<U> *box, int bonus);

  int Own() { return Read(this, 1); }
};

template <typename T>
int Read(Box<T> *box, int bonus) {
  return box->value + bonus;
}

int main() {
  Box<int> box = {4};
  return box.Own() == 5 ? 0 : 1;
}
