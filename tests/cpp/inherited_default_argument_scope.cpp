struct Base {
  typedef int State;
  static const State ready = 7;
};

template <typename T>
struct Derived : Base {
  State get(State state = ready) { return state; }
};

int main() {
  Derived<int> value;
  return value.get() == 7 && value.get(3) == 3 ? 0 : 1;
}
