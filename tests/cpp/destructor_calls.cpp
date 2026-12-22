// The explicit destructor call ([expr.prim.id.dtor]).  A destructor has no name
// of its own, so `x.~T()` and `p->~T()` name the class's destructor *member*
// (`~T`, [class.dtor]/2) and reach it through the same member-call path every
// other member call uses - which is also why the *name* has to be the class the
// operand really has: an alias and a dependent name are both spelled here.
//
// The four shapes the corpus needs, and what each must do:
//   - `p->~Item()` and `p->~Alias()` run the destructor (the alias reaches the
//     class's own `~Item` member, and the call is virtual-dispatching when the
//     destructor is virtual);
//   - `this->items[i].~T()` in a class template runs the destructor of the
//     element type the instance was made with;
//   - `i.~I()` on a scalar is a *pseudo-destructor*: it does nothing;
//   - `b.~Box()` on a class whose destructor does nothing is the implicit
//     trivial destructor, which this tree does not hold as a member.
extern "C" int printf(const char*, ...);

static int live;

struct Item {
  int v;
  Item(int n) : v(n) { live++; }
  ~Item() { live--; }
};

typedef Item Alias;

struct Base {
  int v;
  Base(int n) : v(n) { live++; }
  virtual ~Base() { live--; }
};

struct Derived : Base {
  int extra;
  Derived(int n) : Base(n), extra(n * 2) { live++; }
  ~Derived() { live--; }
};

// The element is destroyed through the class template's own dependent name
// (`this->cell->~T()`), and the storage belongs to the caller, so exactly one
// destructor runs for it - the explicit call is the whole test.
template <class T>
struct Holder {
  T* cell;
  void kill() { this->cell->~T(); }
};

// A class whose destructor does nothing: `b.~Nothing()` is the implicit trivial
// destructor, and the call is a no-op with no member behind it.
struct Nothing {
  int n;
  Nothing() : n(5) {}
};

typedef int Whole;

int main() {
  Item* heap = new Item(4);
  printf("%d %d\n", heap->v, live);
  heap->~Item();
  printf("%d\n", live);

  Item* aliased = new Item(6);
  aliased->~Alias();
  printf("%d\n", live);

  Base* bases[2];
  bases[0] = new Base(1);
  bases[1] = new Derived(2);
  printf("%d %d\n", live, bases[1]->v);
  bases[0]->~Base();
  bases[1]->~Base();
  printf("%d\n", live);

  void* cell = new char[sizeof(Item)];
  Item* placed = new (cell) Item(8);
  Holder<Item> held;
  held.cell = placed;
  printf("%d %d\n", live, held.cell->v);
  held.kill();
  printf("%d\n", live);

  Whole whole = 7;
  whole.~Whole();
  Whole* scalar = &whole;
  scalar->~Whole();
  printf("%d\n", whole);

  Nothing nothing;
  nothing.~Nothing();
  printf("%d\n", nothing.n);
  return 0;
}
