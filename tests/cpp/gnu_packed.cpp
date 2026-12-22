// GNU packed records are observable in sizeof, alignof and member offsets.
// Attribute queries must advertise the attribute implementation, not merely
// accept its spelling.
extern "C" int printf(const char*, ...);

struct __attribute__((packed)) PackedBefore {
  char c;
  int i;
};

struct PackedAfter {
  char c;
  int i;
} __attribute__((__packed__));

struct Natural {
  char c;
  int i;
};

int main() {
#if !defined(__has_attribute)
#error __has_attribute must be defined
#elif !__has_attribute(packed) || !__has_attribute(__packed__)
#error packed must be advertised
#elif __has_attribute(not_a_real_attribute)
#error unknown attributes must not be advertised
#endif
  PackedBefore before = { 1, 0x12345678 };
  PackedAfter after = { 2, 0x12345678 };
  PackedAfter many[2];
  printf("%d %d %d %d\n",
         (int)sizeof(PackedBefore), (int)alignof(PackedBefore),
         (int)sizeof(PackedAfter), (int)alignof(PackedAfter));
  printf("%d %d %d\n",
         (int)((char*)&before.i - (char*)&before),
         (int)((char*)&after.i - (char*)&after),
         (int)sizeof(many));
  return before.i == 0x12345678 && after.i == 0x12345678 ? 0 : 1;
}
