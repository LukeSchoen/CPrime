// Namespace-scope objects: an aggregate built from a braced list, an array of
// unknown bound taking its length from the initializer, and a pointer
// initialized with the address of another object.
extern "C" int printf(const char*, ...);

struct Mat { int a; int b; };
Mat identity{1, 2};

int values[] = {4, 5, 6};

int target = 11;
int* pointer = &target;

int main() {
  printf("%d %d %d\n", identity.a, identity.b, (int)(sizeof(values) / sizeof(values[0])));
  printf("%d %d %d\n", values[0], values[1], values[2]);
  printf("%d\n", *pointer);
  return 0;
}
