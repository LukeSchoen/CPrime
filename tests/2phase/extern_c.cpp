// A name with C language linkage is not qualified by an enclosing namespace:
// that is the point of the linkage.  `<cstdio>` declares `printf` inside
// `namespace std` with `extern "C"`, and the C header declares it again at
// global scope; both must name the one import.
extern "C" int printf(const char*, ...);

namespace std {
  extern "C" int puts(const char*);
}

extern "C" int puts(const char*);

int main() {
  puts("c linkage");
  printf("%d\n", 7);
  return 0;
}
