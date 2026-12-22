// `std::move`, `std::forward`, and the forwarding reference that gives them
// their meaning: a `T&&` parameter of a function template is deduced as `U&`
// when the argument is an lvalue, so `forward<T>` hands an lvalue on as an
// lvalue and an rvalue on as an rvalue.  Getting that wrong moves out of an
// object the caller still owns, so the copy/move counts here are the proof.
//
// Also covers a reference parameter passed on as a reference argument (the
// callee must see the object itself, not the pointer slot that names it).
#include <utility>
#include <cstdio>

int live = 0;

struct Buf {
  int id;
  int* p;
  Buf() : id(-1), p(0) { live++; printf("default %d\n", id); }
  Buf(int v) : id(v), p(new int(v)) { live++; printf("int %d\n", id); }
  Buf(const Buf& o) : id(o.id), p(o.p ? new int(*o.p) : 0) {
    live++;
    printf("copy %d\n", id);
  }
  Buf(Buf&& o) : id(o.id), p(o.p) {
    o.p = 0;
    o.id = -1;
    live++;
    printf("move %d\n", id);
  }
  Buf& operator=(const Buf& o) {
    if (this != &o) {
      delete p;
      p = o.p ? new int(*o.p) : 0;
      id = o.id;
      printf("copy= %d\n", id);
    }
    return *this;
  }
  Buf& operator=(Buf&& o) {
    if (this != &o) {
      delete p;
      p = o.p;
      o.p = 0;
      id = o.id;
      o.id = -1;
      printf("move= %d\n", id);
    }
    return *this;
  }
  ~Buf() {
    live--;
    printf("del %d live=%d\n", id, live);
    delete p;
  }
  int get() const { return p ? *p : -1; }
};

// The forwarding shape: `T&&` plus `forward<T>`.
template <class T>
int forward_into(T&& t) {
  Buf made(std::forward<T>(t));
  return made.get();
}

// A reference parameter passed on as a reference argument.
int read_through(Buf& b) { return b.get(); }
int relay(Buf& b) { return read_through(b); }

int main() {
  Buf a(1);
  printf("a=%d\n", a.get());

  // move is a cast to an xvalue, so this picks the move constructor.
  Buf b(std::move(a));
  printf("b=%d a=%d\n", b.get(), a.get());

  // An lvalue through `T&&` is a copy; an rvalue through it is a move.
  Buf c(2);
  int from_lv = forward_into(c);
  printf("fwd-lv=%d c=%d\n", from_lv, c.get());
  int from_rv = forward_into(std::move(c));
  printf("fwd-rv=%d\n", from_rv);
  printf("c-after=%d\n", c.get());

  printf("relay=%d\n", relay(b));

  // `forward<T>` on a plain local: the reference it returns names the local, so
  // reading it must load through that address.
  int fw = 5;
  int fw2 = std::forward<int>(fw);
  printf("fw=%d\n", fw2);

  // Move assignment steals; copy assignment clones.
  Buf d(3);
  d = std::move(b);
  printf("d=%d b=%d\n", d.get(), b.get());
  Buf e(4);
  e = d;
  printf("e=%d d=%d\n", e.get(), d.get());
  return 0;
}
