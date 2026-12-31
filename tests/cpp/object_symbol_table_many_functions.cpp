// More object symbols than the initial hash capacity must rehash without
// changing any definition or call target.
extern "C" int printf(const char*, ...);

#define ONE(n) int f##n(int x) { return x + 1; } int c##n(int x) { return f##n(x); }
#define EIGHT(p) ONE(p##0) ONE(p##1) ONE(p##2) ONE(p##3) ONE(p##4) ONE(p##5) ONE(p##6) ONE(p##7)
#define SIXTYFOUR(p) EIGHT(p##0) EIGHT(p##1) EIGHT(p##2) EIGHT(p##3) EIGHT(p##4) EIGHT(p##5) EIGHT(p##6) EIGHT(p##7)

SIXTYFOUR(0)
SIXTYFOUR(1)
SIXTYFOUR(2)
SIXTYFOUR(3)
SIXTYFOUR(4)
SIXTYFOUR(5)
SIXTYFOUR(6)
SIXTYFOUR(7)
SIXTYFOUR(8)

int main() {
  int s = c000(0) + c111(0) + c222(0) + c333(0)
        + c444(0) + c555(0) + c666(0) + c777(0) + c804(0);
  printf("%d\n", s);
  return 0;
}
