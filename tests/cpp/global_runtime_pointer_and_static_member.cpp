int calls;
int value(int n) { ++calls; return n; }
int stored = 12;
int* address() { ++calls; return &stored; }

struct Limits {
  static const long long timeout = 3000;
  static const unsigned long long wide = 0x123456789abcdef0ULL;
};

const long long Limits::timeout;
const unsigned long long Limits::wide;
int* const pointer = address();

int main() {
  if (calls != 1 || pointer != &stored) return 1;
  volatile const long long* timeout = &Limits::timeout;
  volatile const unsigned long long* wide = &Limits::wide;
  if (*timeout != 3000) return 2;
  if (*wide != 0x123456789abcdef0ULL) return 3;
  return 0;
}
