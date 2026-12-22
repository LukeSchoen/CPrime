// The variadic calling convention, checked by what the program prints.
extern "C" int printf(const char*, ...);
extern "C" int puts(const char*);

int main() {
  puts("io");
  printf("int=%d char=%c str=%s\n", 42, 'Z', "text");
  printf("float=%f double=%.2f\n", 1.5f, 2.25);
  printf("%d %d %d %d %d\n", 1, 2, 3, 4, 5);
  return 3;
}
