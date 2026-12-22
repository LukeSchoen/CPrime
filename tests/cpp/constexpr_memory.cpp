// The `constexpr` evaluator's memory model: a local array, a pointer to a local,
// a reference bound to a local, an address comparison, a subscript through a
// pointer parameter, and a two-dimensional array - all folded at compile time
// (the static_asserts) and again by the compiled code at run time.
extern "C" int printf(const char*, ...);

constexpr int update() {
  int values[2] = {1, 2};
  values[0] = 7;
  values[1] += 3;
  return values[0] + values[1];
}
constexpr bool array_identity() {
  bool values[1] = {values == &values[0]};
  return values[0];
}
constexpr int through_pointer() {
  int value = 7;
  int *p = &value;
  int &r = value;
  *p = 9;
  return *p + r;
}
constexpr int walk(int *a, int n) {
  int total = 0;
  for (int i = 0; i < n; ++i) total += a[i];
  return total;
}
constexpr int use_walk() {
  int v[3] = {4, 5, 6};
  return walk(v, 3);
}
constexpr int grid() {
  int m[2][2] = {{1, 2}, {3, 4}};
  return m[0][1] + m[1][0];
}
// A *class* object lives in that memory too: it is built member by member from
// its braced initializer (bases first, in declaration order), a member read adds
// the offset the layout gave it, and a class member keeps its address while a
// scalar reads - which is what makes a nested member and a pointer reach it.
struct Cell { int n; };
struct Board { Cell cells[2]; int tag; };
constexpr int cell() {
  Cell c = {5};
  Cell* p = &c;
  return p->n + c.n;
}
constexpr int board() {
  Board b = {{ {1}, {2} }, 3};
  Board* q = &b;
  return b.cells[1].n + q->tag + q->cells[0].n;
}
// A *temporary* of class type lives in that memory too: `H{{7}}` builds the
// object and the member chain reads it, and `V{}` is value-initialized.
constexpr int temporary() { return Board{{ {8}, {9} }, 1}.cells[1].n; }
constexpr int value_init() {
  Cell z{};
  return z.n;
}
static_assert(temporary() == 9, "a member of a braced temporary");
static_assert(value_init() == 0, "a value-initialized local");

// The same object at *namespace* scope: a `constexpr` global's bytes are the
// image's business, so the evaluator builds its own copy from the initializer's
// tokens when an assertion reads a member of it.
constexpr Cell global_cell = {12};
constexpr Board global_board = {{ {4}, {5} }, 6};
static_assert(global_cell.n == 12, "a constexpr global class object");
static_assert(global_board.cells[1].n + global_board.tag == 11, "and a nested one");

static_assert(update() == 12, "update");
static_assert(array_identity(), "array identity");
static_assert(through_pointer() == 18, "pointer and reference");
static_assert(use_walk() == 15, "walk");
static_assert(grid() == 5, "grid");
static_assert(cell() == 10, "a class object and a member through a pointer");
static_assert(board() == 6, "an array of class members");
static_assert(global_board.cells[0].n == 4, "a constexpr global read at namespace scope");

// A *member call* on a constant object: the member's `constexpr` body runs with
// the object's own address as `this` and its data members bound by name, so
// `Cell{5}.get()` is a constant.  The same call on a named global, on a local,
// with an argument, and on the result of another call all go through it.
struct Meter {
  int value;
  constexpr int get() const { return value; }
  constexpr int add(int d = 1) const { return value + d; }
  constexpr Cell cell(int n) const { return Cell{value + n}; }
};
constexpr Meter meter{5};
constexpr int member_calls() {
  Meter local{11};
  return Meter{2}.get() + meter.add(local.get()) + Meter{3}.cell(4).n;
}
static_assert(Meter{5}.get() == 5, "a member call on a temporary");
static_assert(meter.get() == 5, "a member call on a constexpr global");
static_assert(meter.add(4) == 9, "a member call with an argument");
static_assert(meter.add() == 6, "a member call that leaves a parameter to its default");
static_assert(member_calls() == 25, "member calls, named, nested and local");
static_assert(meter.get() < Meter{6}.get(), "a member call in a comparison");

// A namespace-scope *array* and *pointer* in the same memory: the array's
// elements are built from its braces, and a pointer follows its own initializer
// to the object it names, so an element read, a member call on an element and a
// member through the pointer all fold - and the same reads run in `main`.
constexpr Meter meters[2] = {{8}, {9}};
constexpr Meter one_meter{3};
constexpr const Meter* meter_ptr = &one_meter;
constexpr const Cell* cell_ptr = &global_cell;
constexpr int array_element() { return meters[1].get() + meters[0].add(2); }
constexpr int pointer_member() { return meter_ptr->get() + cell_ptr->n; }
static_assert(meters[0].value == 8 && meters[1].value == 9, "elements of a constexpr array global");
static_assert(meters[1].get() == 9, "a member call on an element of a constexpr array");
static_assert(meter_ptr->get() == 3, "a member call through a constexpr pointer global");
static_assert(cell_ptr->n == 12, "a data member through a constexpr pointer global");
static_assert(array_element() == 19, "an element read and a call in one function");
static_assert(pointer_member() == 15, "a member read through each pointer");

// The *address* of a member, and of a member nested inside an array, taken with
// `&` inside a constant expression: the address is the object's own plus the
// offsets the layout gave the sub-objects, and reading it back through the
// pointer uses the *member's* type rather than the class that starts there.
constexpr Cell cell_one = {21};
constexpr Meter meter_two{22};
constexpr Board board_value = {{ {1}, {2} }, 3};
constexpr const int* member_at = &cell_one.n;
constexpr const int* meter_member_at = &meter_two.value;
constexpr const int* element_member_at = &meters[1].value;
constexpr const int* nested_member_at = &board_value.cells[1].n;
static_assert(*member_at == 21, "the address of a member of a constexpr global");
static_assert(*meter_member_at == 22, "a member of another one");
static_assert(*element_member_at == 9, "the address of an element's member");
static_assert(*nested_member_at == 2, "a member two steps in");

// The *extent* of a constant sequence, written the way every array-extent
// constant is written: `sizeof(a) / sizeof(a[0])`.  The operand is unevaluated,
// so the answer comes from its *type* - a name plus the constant `[index]` and
// `.member` suffixes after it - and the sizes are the layout's own.
constexpr int extents[] = {1, 2, 3, 4, 5};
static_assert(sizeof(extents) / sizeof(extents[0]) == 5, "an array extent");
static_assert(sizeof(extents[3]) == 4, "an element by a literal index");
static_assert(sizeof(cell_one) == 4, "a constexpr object");
static_assert(sizeof(meter_two.value) == 4, "a member of one");
static_assert(sizeof(board_value.cells[1]) == 4, "a member two steps in");

int main() {
  constexpr Cell local = {7};
  static_assert(local.n == 7, "a constexpr local, read in an assertion");
  printf("%d %d %d %d %d %d %d %d\n", update(), array_identity() ? 1 : 0,
         through_pointer(), use_walk(), grid(), cell(), board(), local.n);
  printf("%d %d\n", temporary(), value_init());
  printf("%d %d %d %d\n", Meter{5}.get(), meter.add(4), meter.add(), member_calls());
  printf("%d %d\n", array_element(), pointer_member());
  printf("%d %d %d %d\n", *member_at, *meter_member_at, *element_member_at,
         *nested_member_at);
  printf("%d %d %d\n", (int)(sizeof(extents) / sizeof(extents[0])),
         (int)sizeof(board_value.cells[1]), (int)sizeof(meter_two.value));
  return 0;
}
