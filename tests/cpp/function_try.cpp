int live;
int caught;

struct Tracked {
  Tracked() { ++live; }
  ~Tracked() { --live; }
};

int fail_initializer() { throw 7; }

struct Object : Tracked {
  Tracked member;
  Object() try : member() { fail_initializer(); }
  catch (int value) {
    if (value == 7 && live == 0) ++caught;
  }
};

int relay() try {
  throw 11;
} catch (int value) {
  return value;
}

template <class T>
T recover(T value) try {
  throw value;
} catch (T caught_value) {
  return caught_value;
}

int main() {
  try { Object value; return 1; }
  catch (int value) { if (value != 7) return 2; }
  if (caught != 1 || live != 0) return 3;
  if (relay() != 11 || recover(13) != 13) return 4;
  return 0;
}
