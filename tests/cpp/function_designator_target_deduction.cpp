template<class T> T identity(T value) { return value; }

template<class T>
int apply(int (*function)(T), T value) {
  return function(value);
}

struct Functions {
  static int run(int n) { return n + 1; }
  static void run();
};

template<class T>
int invoke(int (*function)(T)) {
  return function(3);
}

template<class T>
int entry(T *) {
  return 1;
}

template<class T, class U>
int entry(T *, U) {
  return 2;
}

template<class T, class U>
int call_entry(int (*function)(T, U), U value) {
  return function((T *)0, value);
}

int main() {
  int (*pointer)(int) = identity;
  if (pointer(5) != 5) return 1;
  if (apply<int>(identity, 5) != 5 || apply(identity, 7) != 7) return 2;
  if (invoke(&Functions::run) != 4) return 3;
  if (call_entry<int *>(&entry<int>, 9) != 2) return 4;
  return 0;
}
