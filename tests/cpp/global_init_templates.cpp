// A namespace-scope initializer can instantiate a function template after the
// unit's ordinary template queues have been drained.  The const object is
// dynamically initialized, so its uses must read storage rather than fold the
// still-zero .bss bytes seen at declaration time.
extern "C" int printf(const char*, ...);

template <typename T>
T all_ones() {
  return (T)(~0);
}

static const unsigned int template_initialized = all_ones<unsigned int>();
static const unsigned int ordinary_initialized = 17;

int main() {
  printf("%u %u\n", template_initialized, ordinary_initialized);
  return template_initialized != 0 && ordinary_initialized == 17 ? 0 : 1;
}
