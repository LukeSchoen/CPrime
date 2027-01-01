// Multiple function templates and member templates must keep their instance
// bodies distinct while later template calls discover earlier deferred uses.
extern "C" int printf(const char*, ...);

template <class T> T plus_one(T value) { return value + 1; }
template <class T> T plus_two(T value) { return value + 2; }

struct Worker {
  template <class T> T run(T value) { return plus_one(value) + plus_two(value); }
};

template <class T>
T run_chain(T value) {
  Worker w;
  return w.run(value) + plus_two(value);
}

int main() {
  printf("%d %d\n", run_chain(4), plus_one(10));
  return 0;
}
