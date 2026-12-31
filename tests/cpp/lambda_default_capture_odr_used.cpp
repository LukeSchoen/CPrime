// A default capture contains only the outer locals its body odr-uses.  An
// unrelated visible local must not be copied into the closure.
#include <cstdio>

struct Tracked {
  int value;
  static int copies;

  Tracked(int input) : value(input) {}
  Tracked(const Tracked &other) : value(other.value) { ++copies; }
};

int Tracked::copies = 0;

template <class F>
struct Holder {
  F callable;
  Holder(F input) : callable(input) {}
  int value() { return callable(); }
};

static int readCaptured()
{
  Tracked unused(7);
  Tracked used(11);
  Tracked::copies = 0;
  auto read = [=]() -> int { return used.value; };
  Holder<decltype(read)> holder = read;
  return holder.value() * 100 + Tracked::copies;
}

int main()
{
  std::printf("%d\n", readCaptured());
  return 0;
}
