// Direct closure construction, member-wise closure copy, nested local-class
// lookup, and a named-local return all exercise object identity: an internal
// self-pointer must name the destination object, and every temporary must be
// destroyed exactly once.
#include <cstdio>

struct Tracked {
  static int alive;
  static int copies;
  const Tracked* self;
  int value;

  Tracked(int number) : self(this), value(number) { ++alive; }
  Tracked(const Tracked& other) : self(this), value(other.value) {
    ++alive;
    ++copies;
  }
  ~Tracked() { --alive; }
};

int Tracked::alive = 0;
int Tracked::copies = 0;

Tracked make_tracked(int value) {
  Tracked local(value);
  return local;
}

struct Outer {
  struct Pair { int key; };

  int nested_local() {
    enum { Offset = 2 };
    static int used = 0;
    struct Local {
      static int identity(int n) { return n; }
      static int compare(const void* p) {
        ++used;
        return Local::identity(((const Pair*)p)->key + Offset);
      }
    };
    Pair pair = {7};
    return Local::compare(&pair) + used;
  }
};

int main() {
  {
    Tracked original(11);
    auto closure = [original]() {
      return original.self == &original && original.value == 11;
    };
    int first = closure();
    {
      auto second = closure;
      if (!first || !second() || Tracked::alive != 3 || Tracked::copies != 2) return 1;
    }
    if (Tracked::alive != 2) return 2;
  }
  if (Tracked::alive != 0) return 3;

  {
    Tracked direct = Tracked(7);
    Tracked copied = Tracked(direct);
    if (direct.self != &direct || copied.self != &copied
        || Tracked::alive != 2 || Tracked::copies != 3) return 4;
  }
  if (Tracked::alive != 0) return 5;

  {
    Tracked returned = make_tracked(19);
    if (returned.self != &returned || returned.value != 19
        || Tracked::alive != 1) return 6;
  }
  if (Tracked::alive != 0) return 7;

  Outer outer;
  int nested = outer.nested_local();
  std::printf("nested=%d alive=%d\n", nested, Tracked::alive);
  return nested == 10 && Tracked::alive == 0 ? 0 : 8;
}
