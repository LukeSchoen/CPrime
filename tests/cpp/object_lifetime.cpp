// Object lifetime: when a destructor runs.  A *named* local is destroyed when its
// scope ends; a *temporary* is destroyed at the end of the statement
// (full-expression) that built it; and the two elisions C++17 guarantees keep a
// copy from happening at all - `T a = T(x);` and `T a = f();` build the object
// where it lives, so a class that owns a resource is never copied into two
// destructors.
//
// `T a = b;` (a real copy) runs the copy constructor, which is what keeps two
// objects from sharing one resource.
//
// The elision is not only for the plain `f(args)` spelling: a *member* call, a
// call through parentheses, and any other expression whose value is a prvalue of
// the type all initialize the object itself.  Those shapes are here because they
// used to materialize a temporary and copy - one destructor too many, and a
// resource owned twice.
#include <cstdio>

int live = 0;

struct G {
  int id;
  G(int i) : id(i) {
    live++;
    printf("make %d\n", id);
  }
  G(const G& o) : id(o.id + 100) {
    live++;
    printf("copy %d\n", id);
  }
  ~G() {
    live--;
    printf("kill %d\n", id);
  }
  // A member function that returns the class by value: the prvalue the
  // declaration initializes from is the member call's own result.
  G shifted(int d) const { return G(id + d); }
};

// A by-value parameter of a class with a copy constructor copies it (that is the
// `pass_through` case below); a *reference* parameter lets the caller's
// temporary be destroyed at the end of the statement that built it, which is
// what `take`/`id_of` are here to show.
void take(const G& g) { printf("take %d\n", g.id); }
int id_of(const G& g) { return g.id; }
G make(int i) { return G(i); }
G pass_through(G g) { return g; }

int main() {
  // A named local outlives the temporary in the same scope.
  {
    G a(1);
    take(G(2));
    printf("after temp live=%d\n", live);
  }
  printf("after scope live=%d\n", live);

  // A temporary in a loop body dies each pass.
  for (int i = 0; i < 2; i++) {
    take(G(10 + i));
  }
  printf("after loop live=%d\n", live);

  // The two guaranteed elisions: no copy is made.
  G e1 = G(20);
  G e2 = make(30);
  printf("elided %d %d live=%d\n", e1.id, e2.id, live);

  // A real copy runs the copy constructor.
  G b(40);
  G c = b;
  printf("copied %d %d live=%d\n", b.id, c.id, live);

  // A returned temporary used as an argument, and one passed through a call.
  printf("%d\n", id_of(make(50)));
  G through = pass_through(G(60));
  printf("through=%d live=%d\n", through.id, live);

  // A member call is a prvalue of the class like any other.
  G e3 = c.shifted(1);
  printf("shifted %d %d live=%d\n", c.id, e3.id, live);

  // So is a call wrapped in parentheses.
  G e4 = (make(70));
  printf("paren %d live=%d\n", e4.id, live);
  return 0;
}
