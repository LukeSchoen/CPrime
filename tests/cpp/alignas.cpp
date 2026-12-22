// lignas on a class, on a namespace-scope object and on a block-scope object:
// the alignment is observable in the layout (sizeof, lignof) and the object
// still initializes.  Moved here from tests/negative/cxx17_gap/ now that the
// specifier is built.
extern "C" int printf(const char*, ...);

struct alignas(64) Cache { char data[64]; };
struct alignas(8) Pair { char a; char b; };
struct Plain { char c; };

alignas(16) int aligned_variable = 7;

int main() {
  printf("%d %d\n", (int)sizeof(Cache), (int)alignof(Cache));
  printf("%d %d\n", (int)sizeof(Pair), (int)alignof(Pair));
  printf("%d %d\n", (int)sizeof(Plain), (int)alignof(Plain));
  printf("%d\n", aligned_variable);
  alignas(32) int local = 9;
  printf("%d\n", local);
  return 0;
}
