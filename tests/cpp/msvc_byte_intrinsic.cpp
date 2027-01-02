extern "C" void __movsb(unsigned char* destination,
                         const unsigned char* source,
                         unsigned long long count);
extern "C" void __stosb(unsigned char* destination,
                         unsigned char value,
                         unsigned long long count);

int main() {
  unsigned char source[4] = {1, 2, 3, 4};
  unsigned char destination[4] = {};
  __movsb(destination, source, 4);
  if (destination[0] != 1 || destination[3] != 4) return 1;
  __stosb(destination, 9, 4);
  return destination[0] == 9 && destination[3] == 9 ? 0 : 2;
}
