// Item 134: a by-value record parameter's own initialization and its return.
// An lvalue argument copy-constructs the parameter, an xvalue move-constructs
// it, and a prvalue of the parameter's own type *is* the parameter object
// ([class.copy.elision], C++17) - no constructor runs at all.  Returning the
// parameter constructs the result from it, with an implicit move.
//
// The class owns a heap int, so a wrong choice of constructor is not only a
// wrong count: a copy where the standard elides leaves an owner too many and
// the destructor count shows it.  Every constructor and destructor is counted
// and printed once at the end, so the test is about the counts and the
// moved-from state, not about destructor ordering.
#include <utility>
#include <cstdio>

int live = 0;
int copies = 0;
int moves = 0;

struct Buf {
  int id;
  int* p;
  Buf(int v) : id(v), p(new int(v)) { live++; }
  Buf(const Buf& o) : id(o.id), p(o.p ? new int(*o.p) : 0) { copies++; live++; }
  Buf(Buf&& o) : id(o.id), p(o.p) {
    o.p = 0;
    o.id = -1;
    moves++;
    live++;
  }
  ~Buf() {
    live--;
    delete p;
  }
  int get() const { return p ? *p : -1; }
};

void sink(Buf b) { printf("sink %d\n", b.get()); }
int eat(Buf b) { return b.get(); }
Buf through(Buf b) { return b; }               // returns the parameter itself
Buf fresh(Buf b) { return Buf(b.get() + 1); }  // returns a fresh object

int main() {
  // An lvalue argument copies; the caller's object is untouched.
  Buf a(1);
  sink(a);
  printf("a=%d\n", a.get());

  // An xvalue argument moves; the caller's object is left empty.
  int rv = eat(static_cast<Buf&&>(a));
  printf("rv=%d a=%d\n", rv, a.get());

  // The same through `std::move`.
  Buf b(2);
  sink(std::move(b));
  printf("b=%d\n", b.get());

  // A prvalue argument is the parameter object: C++17 elides the copy even
  // though the class declares one.
  sink(Buf(4));

  // Returning the parameter constructs the result from it - a move.
  Buf d = through(Buf(5));
  printf("d=%d\n", d.get());

  Buf c(3);
  Buf e = through(std::move(c));
  printf("e=%d c=%d\n", e.get(), c.get());

  // A fresh returned object, from an elided parameter.
  Buf f = fresh(Buf(6));
  printf("f=%d\n", f.get());

  printf("copies=%d moves=%d live=%d\n", copies, moves, live);
  return 0;
}
