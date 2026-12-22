// Each template argument gets its own bounded constant-evaluator object and
// symbol tables.  More than sixty-four independent function-address arguments
// must remain distinct without exhausting one translation-unit-wide table.
template <void (*Function)()>
struct Entry {
};

#define DEFINE_ENTRY(N) \
  void function_##N() {} \
  typedef Entry<&function_##N> Entry##N;

#define DEFINE_TEN(A, B, C, D, E, F, G, H, I, J) \
  DEFINE_ENTRY(A) DEFINE_ENTRY(B) DEFINE_ENTRY(C) DEFINE_ENTRY(D) \
  DEFINE_ENTRY(E) DEFINE_ENTRY(F) DEFINE_ENTRY(G) DEFINE_ENTRY(H) \
  DEFINE_ENTRY(I) DEFINE_ENTRY(J)

DEFINE_TEN(0, 1, 2, 3, 4, 5, 6, 7, 8, 9)
DEFINE_TEN(10, 11, 12, 13, 14, 15, 16, 17, 18, 19)
DEFINE_TEN(20, 21, 22, 23, 24, 25, 26, 27, 28, 29)
DEFINE_TEN(30, 31, 32, 33, 34, 35, 36, 37, 38, 39)
DEFINE_TEN(40, 41, 42, 43, 44, 45, 46, 47, 48, 49)
DEFINE_TEN(50, 51, 52, 53, 54, 55, 56, 57, 58, 59)
DEFINE_TEN(60, 61, 62, 63, 64, 65, 66, 67, 68, 69)

int choose(Entry0 *);
long choose(Entry1 *);

int main()
{
  Entry1 value;
  return sizeof(choose(&value)) == sizeof(long) ? 0 : 1;
}
