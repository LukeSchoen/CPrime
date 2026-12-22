// The shipped <memory>: `unique_ptr` and `make_unique`.  A smart pointer is
// where several of the wave-two mechanisms meet - a class template with a
// dependent member type, `operator->`/`operator*`, a conversion operator for
// `if (p)`, a move constructor and a destructor that deletes - so it is a good
// end-to-end proof that they compose.
//
// The test uses only what CPrime's own <memory> also provides, so the same
// source is a fair oracle: the constructors,
// the move assignment, `operator->`/`operator*`, `get`, `reset`, the explicit
// conversion to bool, and `make_unique` with zero or one argument.  `make_unique`
// with an arbitrary argument list needs parameter packs, which are not built, so
// the one-argument and no-argument forms are shipped instead.
#include <memory>
#include <cstdio>

int live = 0;

struct Widget {
  int id;
  Widget() : id(0) { live++; printf("new %d\n", id); }
  Widget(int i) : id(i) { live++; printf("new %d\n", id); }
  ~Widget() {
    live--;
    printf("del %d\n", id);
  }
  int show() const { return id; }
};

std::unique_ptr<Widget> build(int i) {
  return std::make_unique<Widget>(i);
}

int main() {
  std::unique_ptr<Widget> a(new Widget(1));
  printf("a=%d live=%d\n", a->show(), live);

  std::unique_ptr<Widget> b = build(2);
  printf("b=%d %d live=%d\n", (*b).show(), (a ? 1 : 0), live);

  // Ownership moves, it does not copy.
  std::unique_ptr<Widget> c = static_cast<std::unique_ptr<Widget>&&>(b);
  printf("c=%d b-null=%d live=%d\n", c->show(), (b ? 1 : 0), live);

  // `get` leaves the ownership where it is; only one object is ever destroyed.
  Widget* raw = c.get();
  printf("raw=%d c-null=%d live=%d\n", raw->show(), (c ? 1 : 0), live);

  // A default-constructed unique_ptr owns nothing and deletes nothing.
  std::unique_ptr<Widget> empty;
  printf("empty=%d live=%d\n", (empty ? 1 : 0), live);

  // `reset` replaces what is owned, deleting the old object.
  std::unique_ptr<Widget> d(new Widget(3));
  d.reset(new Widget(4));
  printf("d=%d live=%d\n", d->show(), live);

  // `make_unique` with no argument value-initializes.
  std::unique_ptr<Widget> e = std::make_unique<Widget>();
  printf("e=%d live=%d\n", e->show(), live);
  return 0;
}
