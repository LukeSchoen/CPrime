// The partner of early_bound.cpp: the same program with the two declarations
// swapped, so the definition sees the exact match `pick(char)`.  The two files
// differ only in where a declaration sits, and their output differs - which is
// what proves the binding really happens at the definition.
extern "C" int printf(const char*, ...);

static void pick(char) { printf("char\n"); }

template <class T>
void use(T) { pick('a'); }

static void pick(int) { printf("int\n"); }

int main() {
  use(0);
  use(1.5);
  return 0;
}
