// A *constructor template* reached as a conversion: a value of another type
// reaching a class parameter through the class's own `template <class F>
// C(F)` ([over.best.ics], the user-defined conversion sequence).  The
// constructor template is deduced and instantiated for the source type; its
// *instance* is what the conversion calls, exactly as a non-template converting
// constructor is.  This is `std::function<...> f = lambda;`.
#include <cstdio>

struct Counted {
  int kind;
  Counted() : kind(0) {}
  template <class F> Counted(F f) : kind(1) { (void)f; }
};

struct Payload { int v; };

int classify(Counted c) { return c.kind; }

int main() {
  Counted a = 5;                 // scalar source: a ctor template conversion
  Counted b = Payload{3};        // class source, by value
  std::printf("%d %d %d\n", a.kind, b.kind, classify(7));
  return 0;
}
