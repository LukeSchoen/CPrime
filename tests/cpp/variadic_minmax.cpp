// Fixed and trailing-pack function templates can produce the same concrete
// signature when the call leaves the pack empty.  They remain separate
// candidates; partial ordering chooses the fixed form instead of collapsing
// the two by their current COFF spelling.
extern "C" int printf(const char*, ...);

template <class T>
T clMin(const T& value) { return value; }

template <class T, class... Args>
T clMin(const T& value, Args... args) {
  T rest = clMin(args...);
  return value < rest ? value : rest;
}

template <class T>
T clMax(const T& value) { return value; }

template <class T, class... Args>
T clMax(const T& value, Args... args) {
  T rest = clMax(args...);
  return value > rest ? value : rest;
}

int main() {
  printf("%d %d %d %d\n",
         clMin(3, 1, 2), clMax(3, 1, 2),
         clMin(3, 1), clMax(3, 1));
  return 0;
}
