typedef unsigned char u8;
typedef unsigned long long u64;

u64 advance(const u8* p, u64 bytes) {
  const u8* cursor = p;
  cursor += bytes;
  return (u64)(cursor - p);
}

int main() {
  const u8 bytes[4] = {1, 2, 3, 4};
  return advance(bytes, 3) == 3 && bytes[3] == 4 ? 0 : 1;
}
