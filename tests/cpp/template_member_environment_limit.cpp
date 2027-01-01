template<class T0, class T1, class T2, class T3, class T4,
         class T5, class T6, class T7, class T8, class T9>
struct Outer {
  template<class U>
  int measure(U) {
    return sizeof(T0) + sizeof(T1) + sizeof(T2) + sizeof(T3) + sizeof(T4)
         + sizeof(T5) + sizeof(T6) + sizeof(T7) + sizeof(T8) + sizeof(T9)
         + sizeof(U);
  }
};

int main() {
  Outer<int, int, int, int, int, int, int, int, int, char> outer;
  return outer.measure(short(0)) != 39;
}
