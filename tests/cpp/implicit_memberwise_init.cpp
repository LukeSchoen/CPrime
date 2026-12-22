// A class with no declared copy/move constructor still gets implicit ones.
// Direct initialization from an xvalue must move each owning member, and
// aggregate members initialized from lvalues must copy them rather than share
// their storage and free it twice.
extern "C" int printf(const char *, ...);

struct Buffer {
  int *p;
  Buffer() : p(new int(7)) {}
  Buffer(const Buffer &o) : p(new int(*o.p)) {}
  Buffer(Buffer &&o) : p(o.p) { o.p = nullptr; }
  ~Buffer() { delete p; }
};

struct Pair {
  Buffer first;
  Buffer second;
};

template<typename T>
T &&move_it(T &v) {
  return static_cast<T &&>(v);
}

int main() {
  Pair source;
  Pair moved(move_it(source));

  Pair original;
  Pair copied{ original.first, original.second };

  int moved_ok = source.first.p == nullptr && source.second.p == nullptr
                 && moved.first.p != nullptr && moved.second.p != nullptr;
  int copied_ok = original.first.p != copied.first.p
                  && original.second.p != copied.second.p
                  && *copied.first.p == 7 && *copied.second.p == 7;
  printf("moved %d\n", moved_ok);
  printf("copied %d\n", copied_ok);
  return moved_ok && copied_ok ? 0 : 1;
}
