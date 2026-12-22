// Passing an xvalue to a by-value class parameter must use the implicit move
// constructor even when the class declares no copy/move constructor of its own.
// A byte copy duplicates an owning member's pointer and frees it twice.
extern "C" int printf(const char *, ...);

static int *live_ptrs[64];
static int nlive;
static int double_free;

static void track_new(int *p) {
  for (int i = 0; i < nlive; ++i) {
    if (live_ptrs[i] == p) {
      double_free = 1;
      return;
    }
  }
  if (nlive < 64) live_ptrs[nlive++] = p;
}

static void track_free(int *p) {
  for (int i = 0; i < nlive; ++i) {
    if (live_ptrs[i] == p) {
      live_ptrs[i] = live_ptrs[--nlive];
      return;
    }
  }
  double_free = 1;
}

struct Resource {
  int *p;
  Resource() : p(new int(7)) { track_new(p); }
  Resource(const Resource &o) : p(new int(*o.p)) { track_new(p); }
  Resource(Resource &&o) : p(o.p) { o.p = nullptr; }
  ~Resource() {
    if (!p) return;
    track_free(p);
    delete p;
    p = nullptr;
  }
};

struct Item {
  Resource res;
  int n;
};

template<typename T>
T &&fwd(T &v) {
  return static_cast<T &&>(v);
}

static void take(Item x) {
  printf("take %d\n", x.res.p ? x.n : -1);
}

template<typename... Args>
static void inner(Args... args) {
  take(fwd<Args>(args)...);
}

template<typename... Args>
static void outer(Args... args) {
  inner(fwd<Args>(args)...);
}

int main() {
  Item a;
  a.n = 5;
  take(fwd<Item>(a));
  printf("moved %d\n", a.res.p == nullptr);
  outer(Item{});
  printf("double_free %d\n", double_free);
  return double_free;
}
