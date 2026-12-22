// The shipped <memory>'s other half: `shared_ptr` and the forwarding
// `make_unique`.  Both rest on wave-two mechanisms - a class template whose
// control block is another class template, copy and move constructors that count
// owners, a destructor that deletes, and `make_unique<T>(args...)` forwarding a
// parameter pack into the constructor call.
//
// The test prints the owner *count* and the object's lifetime at every step, so
// a missing copy, a double delete or a leaked object all show up as a different
// line.  It uses only what CPrime's own <memory> also provides, so the same
// source is a fair oracle.
#include <memory>
#include <cstdio>

int live = 0;

struct Widget {
  int id;
  Widget() : id(0) { live++; printf("new %d\n", id); }
  Widget(int i) : id(i) { live++; printf("new %d\n", id); }
  Widget(int i, int j) : id(i * 10 + j) { live++; printf("new %d\n", id); }
  ~Widget() {
    live--;
    printf("del %d live=%d\n", id, live);
  }
  int show() const { return id; }
};

int main() {
  std::shared_ptr<Widget> a(new Widget(1));
  printf("a=%d use=%d live=%d\n", a->show(), (int)a.use_count(), live);

  {
    std::shared_ptr<Widget> b = a;              // a copy: two owners
    printf("b=%d use=%d\n", b->show(), (int)a.use_count());
    std::shared_ptr<Widget> c = std::move(b);   // a move: the count stays two
    printf("c=%d b-null=%d use=%d\n", c->show(), (b ? 1 : 0), (int)a.use_count());
    std::shared_ptr<Widget> d(new Widget(2));   // a different object
    printf("d=%d a=%d use=%d\n", d->show(), a->show(), (int)a.use_count());
  }                                             // c and d die; a still owns one
  printf("after-scope a=%d use=%d live=%d\n", a->show(), (int)a.use_count(), live);

  std::shared_ptr<Widget> e = a;                // two owners again
  a.reset();                                    // one
  printf("reset use=%d a-null=%d live=%d\n", (int)e.use_count(), (a ? 1 : 0), live);
  e.reset();                                    // the last owner: the object dies
  printf("last live=%d\n", live);

  std::shared_ptr<Widget> f(new Widget(3));
  std::shared_ptr<Widget> g;
  g = f;                                        // copy assignment
  printf("assign use=%d f=%d\n", (int)f.use_count(), f->show());
  g.reset(new Widget(4));                       // the old object loses an owner
  printf("reassign f=%d g=%d live=%d\n", f->show(), g->show(), live);

  // A forwarding `make_unique`: the pack becomes the constructor's arguments.
  std::unique_ptr<Widget> u = std::make_unique<Widget>(5, 6);
  printf("unique=%d live=%d\n", u->show(), live);
  std::unique_ptr<Widget> u2 = std::make_unique<Widget>();
  printf("unique2=%d live=%d\n", u2->show(), live);
  return 0;
}
