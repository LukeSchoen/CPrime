// A null pointer constant is the integer literal `0` (or `nullptr`), and it
// converts to any pointer type.  Real code writes it in argument lists, in
// default arguments, in global initializers, and as the terminator of a
// hand-written table - so each of those is here.
extern "C" int printf(const char*, ...);

struct Row { const char* name; int value; };

static const Row k_rows[] = {
  {"one", 1},
  {"two", 2},
  {0, 0}                 // the table's own terminator
};

static const char* g_none = 0;
static int* g_zero = nullptr;

static int wants_ptr(int* p) { return p ? 1 : 0; }
static int wants_chars(const char* s, int fallback = 0) { return s ? (int)s[0] : fallback; }

// The other shapes CPrime accepts as a null pointer constant: an integer constant
// expression that folds to zero (`1 - 1`, `sizeof(int) - 4`, `0L`, `(int)0`) and
// an enum whose value is zero.  A `char` or `short` zero, a `bool`, a floating
// zero and every non-zero value are refused - `tests/negative/pointer_from_integer.cpp`
// is that half of the rule.
enum Nothing { nothing = 0 };
static int* g_folded = 1 - 1;
static int* g_sized = sizeof(int) - 4;
static long* g_long = 0L;
static int* g_enum = nothing;

int main() {
  printf("%d %d %d\n", wants_ptr(0), wants_ptr(g_zero), wants_chars(0, 7));
  printf("%d %d\n", k_rows[1].value, k_rows[2].name == 0);
  printf("%d %d\n", g_none == 0, g_zero == 0);
  printf("%d %d %d %d\n", g_folded == 0, g_sized == 0, g_long == 0, g_enum == 0);
  return 0;
}
