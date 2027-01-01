enum Small { small = 255 } __attribute__((packed));
enum __attribute__((packed)) Signed { low = -128, high = 127 };
enum Wide { wide = 256 } __attribute__((packed));
enum SignedWide { negative = -129 } __attribute__((packed));
enum Larger { larger = 65536 } __attribute__((packed));
enum Fixed : unsigned int { fixed = 1 } __attribute__((packed));

int main() {
  Small a = small;
  Signed b = low;
  Wide c = wide;
  SignedWide d = negative;
  return sizeof(a) != 1 || sizeof(b) != 1 || sizeof(c) != 2
      || sizeof(d) != 2 || sizeof(Larger) != 4 || sizeof(Fixed) != 4
      || a != 255 || b != -128 || c != 256 || d != -129;
}
