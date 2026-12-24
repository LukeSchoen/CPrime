// General inline assembly regression: tied read/write operands, a separate
// input, a memory output, clobbers, and the legacy high/low-byte spelling.
int main() {
  long long x = 37;
  __asm__ volatile("addq $5, %0" : "+r"(x));
  if (x != 42) return 1;

  long long y = 0;
  __asm__ volatile("movq %1, %0" : "=r"(y) : "r"(x) : "cc");
  if (y != 42) return 2;

  long long z = 0;
  __asm__ volatile("movq %1, %0" : "=m"(z) : "r"(42LL));
  if (z != 42) return 3;

  long long q = 21;
  __asm__ volatile("addq %0, %0" : "+r"(q) : : "rbx", "memory", "cc");
  if (q != 42) return 4;

  unsigned short s = 0x1234u;
  __asm__("xchgb %b0,%h0" : "=Q"(s) : "0"(s));
  if (s != 0x3412u) return 5;

  int named = 41;
  __asm__("addl $1, %[value]" : [value] "+r"(named) : : "cc");
  if (named != 42) return 6;

  long long alternative = 41;
  __asm__ volatile("" : "+m,r"(alternative));
  if (alternative != 41) return 7;

  int immediate = 0;
  __asm__ volatile("" ::: "memory");
  __asm__ volatile("" :: );
  __asm__ volatile("movl %1, %0" : "=r"(immediate) : "n"(6 * 7));
  if (immediate != 42) return 8;
  return 0;
}
