/* A non-type template parameter declared with a single-token type (`Colour`)
   is derived once per definition; every argument must still be validated
   against that type.  Cycle 65 caches the derivation. */
enum Colour { red, green, blue };

template<class T, Colour c> struct Tag {
  static int value() { return (int)c + (int)sizeof(T) - (int)sizeof(T); }
};

template<Colour c> int as_int() { return (int)c; }

int main() {
  Tag<int, red> first;
  Tag<long, green> second;
  Tag<char, blue> third;
  return first.value() != 0 || second.value() != 1 || third.value() != 2
      || as_int<red>() != 0 || as_int<blue>() != 2;
}
